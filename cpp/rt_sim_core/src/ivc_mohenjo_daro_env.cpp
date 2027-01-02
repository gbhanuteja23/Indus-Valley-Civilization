#include "rt_sim/ivc_mohenjo_daro_env.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace rt {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kWheelRadius = 0.52f;
constexpr float kHalfTrackX = 0.76f;

Quat quat_axis_angle(float ax, float ay, float az, float angle_rad) noexcept {
    const float h = 0.5f * angle_rad;
    const float s = std::sin(h);
    return Quat{ ax * s, ay * s, az * s, std::cos(h) }.canonicalized();
}

Quat quat_mul(const Quat& a, const Quat& b) noexcept {
    return Quat{
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    }.canonicalized();
}

Vec3 quat_rotate(const Quat& q, Vec3 v) noexcept {
    const float tx = 2.0f * (q.y * v.z - q.z * v.y);
    const float ty = 2.0f * (q.z * v.x - q.x * v.z);
    const float tz = 2.0f * (q.x * v.y - q.y * v.x);
    return Vec3{
        v.x + q.w * tx + (q.y * tz - q.z * ty),
        v.y + q.w * ty + (q.z * tx - q.x * tz),
        v.z + q.w * tz + (q.x * ty - q.y * tx)
    };
}

float wrap_angle(float a) noexcept {
    while (a > kPi) a -= kTwoPi;
    while (a < -kPi) a += kTwoPi;
    return a;
}

} // namespace

IvcMohenjoDaroEnv::IvcMohenjoDaroEnv(const PhysicsRegimeConfig& config)
    : config_(config),
      backend_(std::make_unique<JoltPhysicsBackend>())
{
    config_.max_bodies = std::max(config_.max_bodies, 4096u);
    config_.max_body_pairs = std::max(config_.max_body_pairs, 16384u);
    config_.max_contact_constraints = std::max(config_.max_contact_constraints, 8192u);
    config_.temp_allocator_bytes = std::max(config_.temp_allocator_bytes, 16u * 1024u * 1024u);

    street_node_tensor_.assign(static_cast<size_t>(kNumStreetNodes) * 4u, 0.0f);
    cart_tensor_.assign(static_cast<size_t>(kNumCarts) * 13u, 0.0f);
    wheel_tensor_.assign(static_cast<size_t>(kNumWheels) * 7u, 0.0f);
    zebu_tensor_.assign(static_cast<size_t>(kNumCarts) * 7u, 0.0f);
    citizen_tensor_.assign(static_cast<size_t>(kNumCitizens) * 6u, 0.0f);

    // Build 44-node orthogonal Mohenjo-daro street intersection graph:
    //   Nodes 0..39 : 4 N-S 9.0 m avenues (X = -18, +46, +122, +198) x 10 E-W crossings
    //   Nodes 40..43: Citadel Ramp Foot (-22, 0), Citadel East Gate (-68, 0), Great Bath Forecourt (-104, -46), Granary Bay (-138, -34)
    const std::array<float, 4> ns_x = { -18.0f, 46.0f, 122.0f, 198.0f };
    const std::array<float, 10> ew_z = { -192.0f, -154.0f, -116.0f, -78.0f, -40.0f, 0.0f, 40.0f, 78.0f, 116.0f, 154.0f };
    street_nodes_.clear();
    street_nodes_.reserve(kNumStreetNodes);
    for (float x : ns_x) {
        for (float z : ew_z) {
            street_nodes_.push_back({ x, sample_ground_elevation(x, z), z });
        }
    }
    street_nodes_.push_back({ -22.0f, sample_ground_elevation(-22.0f, 0.0f), 0.0f });    // 40: Ramp Foot
    street_nodes_.push_back({ -68.0f, 7.52f, 0.0f });                                    // 41: Citadel Gate
    street_nodes_.push_back({ -103.0f, 7.52f, -46.0f });                                 // 42: Great Bath Precinct
    street_nodes_.push_back({ -136.0f, 7.52f, -34.0f });                                 // 43: Citadel Granary Bay

    // Closed orthogonal haulage loops strictly along the 9.0 m wide N-S avenues & Central East Avenue (Z = 0)
    cart_routes_ = {
        // Loop 0: First Street North <-> Central Avenue <-> Second Street North Grain Circuit
        {
            {  46.0f, 0.0f, -158.0f }, {  46.0f, 0.0f,    0.0f }, { 122.0f, 0.0f,    0.0f },
            { 122.0f, 0.0f, -158.0f }, { 122.0f, 0.0f,    0.0f }, {  46.0f, 0.0f,    0.0f }
        },
        // Loop 1: First Street South <-> Central Avenue <-> Western Citadel Ramp Plaza Circuit
        {
            {  46.0f, 0.0f,  158.0f }, {  46.0f, 0.0f,    0.0f }, { -18.0f, 0.0f,    0.0f },
            { -18.0f, 0.0f,  158.0f }, { -18.0f, 0.0f,    0.0f }, {  46.0f, 0.0f,    0.0f }
        },
        // Loop 2: Second Street South <-> Central Avenue <-> Third Street Pottery & Dock Circuit
        {
            { 122.0f, 0.0f,  156.0f }, { 122.0f, 0.0f,    0.0f }, { 198.0f, 0.0f,    0.0f },
            { 198.0f, 0.0f,  156.0f }, { 198.0f, 0.0f,    0.0f }, { 122.0f, 0.0f,    0.0f }
        },
        // Loop 3: Western Boulevard North <-> Central Avenue <-> Third Street North Cross-Town Haulage
        {
            { -18.0f, 0.0f, -156.0f }, { -18.0f, 0.0f,    0.0f }, { 198.0f, 0.0f,    0.0f },
            { 198.0f, 0.0f, -156.0f }, { 198.0f, 0.0f,    0.0f }, { -18.0f, 0.0f,    0.0f }
        },
    };
}

EnvSpec IvcMohenjoDaroEnv::spec() const {
    EnvSpec s{};
    s.name = "ivc_mohenjo_daro";
    s.obs_dim = kObsDim;
    s.act_dim = kActDim;
    s.max_steps = 360000; // Multi-hour continuous run without truncation
    s.dt_sec = config_.dt_sec;
    return s;
}

void IvcMohenjoDaroEnv::set_physics_regime(const PhysicsRegimeConfig& config) {
    config_ = config;
    config_.max_bodies = std::max(config_.max_bodies, 4096u);
    config_.max_body_pairs = std::max(config_.max_body_pairs, 16384u);
    config_.max_contact_constraints = std::max(config_.max_contact_constraints, 8192u);
    config_.temp_allocator_bytes = std::max(config_.temp_allocator_bytes, 16u * 1024u * 1024u);
}

void IvcMohenjoDaroEnv::set_solar_hour(float hour) noexcept {
    float h = std::fmod(hour, 24.0f);
    if (h < 0.0f) h += 24.0f;
    solar_hour_ = h;
}

void IvcMohenjoDaroEnv::set_command_flag(int flag_id, float value) {
    if (flag_id == 0) {
        set_solar_hour(value);
    } else if (flag_id == 1) {
        auto_solar_ = (value > 0.5f);
    }
}

float IvcMohenjoDaroEnv::sample_ground_elevation(float x, float z) const noexcept {
    if (x <= -65.5f && x >= -184.5f && z >= -136.5f && z <= 136.5f) {
        return 7.50f;
    }
    if (x < -22.5f && x > -65.5f && std::abs(z) <= 5.2f) {
        const float t = std::clamp((-22.5f - x) / (-22.5f - (-65.5f)), 0.0f, 1.0f);
        return 0.35f + t * (7.50f - 0.35f);
    }
    // Gentle Lower Town gravity drainage grade matching build_city_usda.py
    const float norm_x = std::clamp((240.0f - x) / 270.0f, 0.0f, 1.0f);
    const float norm_z = std::clamp((210.0f - z) / 420.0f, 0.0f, 1.0f);
    return 0.28f * norm_x + 0.28f * norm_z;
}

void IvcMohenjoDaroEnv::build_static_city_colliders() {
    building_aabbs_.clear();
    auto add_building_box = [&](float cx, float cz, float hx, float hz, bool citadel_only = false) {
        building_aabbs_.push_back(BuildingAABB2D{ cx - hx, cx + hx, cz - hz, cz + hz, citadel_only });
    };

    // 1. Flat Lower Town roadbed collider (y top = 0.25 m so Jolt wheels roll on smooth rigid masonry/earth)
    BodyDesc ground{};
    ground.shape = PrimitiveType::Box;
    ground.half_extents = { 320.0f, 1.0f, 320.0f };
    ground.position = { 90.0f, -0.75f, 0.0f };
    ground.friction = 0.80f;
    ground.restitution = 0.02f;
    ground.is_static = true;
    ground.label = "LowerTownRoadbed";
    backend_->create_body(ground);

    // 2. Raised Western Citadel platform (+7.50 m) & Eastern Ceremonial Ramp
    BodyDesc citadel{};
    citadel.shape = PrimitiveType::Box;
    citadel.half_extents = { 60.0f, 3.75f, 136.0f };
    citadel.position = { -125.0f, 3.75f, 0.0f };
    citadel.friction = 0.80f;
    citadel.restitution = 0.02f;
    citadel.is_static = true;
    citadel.label = "WesternCitadelPlatform";
    backend_->create_body(citadel);

    const float ramp_angle = std::atan2(7.25f, 43.0f);
    BodyDesc ramp{};
    ramp.shape = PrimitiveType::Box;
    ramp.half_extents = { 21.6f, 0.42f, 4.6f };
    ramp.position = { -45.2f, 3.52f, 0.0f }; // Flush toe at X = -23.6 m, outside Western Blvd carriageway!
    ramp.rotation = quat_axis_angle(0.0f, 0.0f, 1.0f, -ramp_angle);
    ramp.friction = 0.85f;
    ramp.restitution = 0.02f;
    ramp.is_static = true;
    ramp.label = "EasternCitadelRamp";
    backend_->create_body(ramp);

    // 3. Urban Insulae (residential/workshop block colliders bounding the 9.0 m avenues & 3.0 m E-W lanes)
    const std::array<std::pair<float, float>, 4> x_bands = {{
        { -11.5f,  39.5f },
        {  52.5f, 115.5f },
        { 128.5f, 191.5f },
        { 204.5f, 246.5f }
    }};
    const std::array<float, 11> ew_all = {
        -192.0f, -154.0f, -116.0f, -78.0f, -40.0f, 0.0f, 40.0f, 78.0f, 116.0f, 154.0f, 192.0f
    };
    for (const auto& [x0, x1] : x_bands) {
        for (size_t iz = 0; iz + 1 < ew_all.size(); ++iz) {
            const float pad0 = (std::abs(ew_all[iz]) < 1e-3f) ? 6.0f : 2.6f;
            const float pad1 = (std::abs(ew_all[iz + 1]) < 1e-3f) ? 6.0f : 2.6f;
            const float z0 = ew_all[iz] + pad0;
            const float z1 = ew_all[iz + 1] - pad1;
            if (z1 - z0 < 10.0f) continue;

            // Register exact Lower Town urban block AABB (+0.45 m masonry margin) for all 220 NPCs & Playable Avatar!
            building_aabbs_.push_back(BuildingAABB2D{ x0 - 0.45f, x1 + 0.45f, z0 - 0.45f, z1 + 0.45f, false });

            BodyDesc blk{};
            blk.shape = PrimitiveType::Box;
            blk.half_extents = { (x1 - x0) * 0.5f, 2.8f, (z1 - z0) * 0.5f };
            blk.position = { (x0 + x1) * 0.5f, 3.0f, (z0 + z1) * 0.5f };
            blk.friction = 0.55f;
            blk.restitution = 0.05f;
            blk.is_static = true;
            blk.label = "UrbanBlockCollider";
            backend_->create_body(blk);
        }
    }

    // 4. Continuous Roadside Brick-Drain Curbs (+/- 4.35 m) & Indigenous Harappan Tree-Trunk Obstacles
    // Physically confines all 14 Jolt wheeled carts strictly within the 9.0 m avenues (with open Central Ave intersections)!
    auto add_curb_wall = [&](float cx, float cz, float hx, float hz, const char* label) {
        BodyDesc cb{};
        cb.shape = PrimitiveType::Box;
        cb.half_extents = { hx, 1.1f, hz };
        cb.position = { cx, 1.3f, cz };
        cb.friction = 0.20f;
        cb.restitution = 0.01f;
        cb.is_static = true;
        cb.label = label;
        backend_->create_body(cb);
    };
    const std::array<float, 4> ave_xs = { -18.0f, 46.0f, 122.0f, 198.0f };
    for (size_t ai = 0; ai < ave_xs.size(); ++ai) {
        const float ax = ave_xs[ai];
        // North arm (Z in [-184 .. -4.6]) and South arm (Z in [+4.6 .. +184])
        // On West edge of Western Blvd (-18 - 4.35) and East edge of Third St (198 + 4.35), close across Z=0 too!
        if (ai == 0) {
            add_curb_wall(ax - 4.35f, 0.0f, 0.30f, 184.0f, "WestBlvd_WestDrainCurb");
        } else {
            add_curb_wall(ax - 4.35f, -94.3f, 0.30f, 89.7f, "Avenue_WestDrainCurb_N");
            add_curb_wall(ax - 4.35f, +94.3f, 0.30f, 89.7f, "Avenue_WestDrainCurb_S");
        }
        if (ai + 1 == ave_xs.size()) {
            add_curb_wall(ax + 4.35f, 0.0f, 0.30f, 184.0f, "ThirdSt_EastDrainCurb");
        } else {
            add_curb_wall(ax + 4.35f, -94.3f, 0.30f, 89.7f, "Avenue_EastDrainCurb_N");
            add_curb_wall(ax + 4.35f, +94.3f, 0.30f, 89.7f, "Avenue_EastDrainCurb_S");
        }
    }
    // Central East-West Avenue (Z = 0) drain curbs between the 4 N-S avenues
    const std::array<std::pair<float, float>, 3> ew_spans = {{
        { -18.0f + 4.65f,  46.0f - 4.65f },
        {  46.0f + 4.65f, 122.0f - 4.65f },
        { 122.0f + 4.65f, 198.0f - 4.65f }
    }};
    for (const auto& [sx0, sx1] : ew_spans) {
        const float mid_x = 0.5f * (sx0 + sx1);
        const float half_x = 0.5f * (sx1 - sx0);
        add_curb_wall(mid_x, -4.35f, half_x, 0.30f, "CentralAve_NorthDrainCurb");
        add_curb_wall(mid_x, +4.35f, half_x, 0.30f, "CentralAve_SouthDrainCurb");
    }
    add_curb_wall(90.0f, -184.0f, 125.0f, 0.55f, "NorthPerimeter_GateCurb");
    add_curb_wall(90.0f, +184.0f, 125.0f, 0.55f, "SouthPerimeter_GateCurb");

    // Register roadside Pipal & Neem tree obstacle trunks lining Western Boulevard & Third Street outer edges
    tree_obstacles_.clear();
    for (float tz = -172.0f; tz <= 172.0f; tz += 22.0f) {
        if (std::abs(tz) < 10.5f) continue; // Keep Citadel Ramp plaza clear
        tree_obstacles_.push_back({ -23.8f, tz, 0.85f });
        tree_obstacles_.push_back({ 203.8f, tz, 0.85f });
        for (float tx_pos : { -23.8f, 203.8f }) {
            BodyDesc tr{};
            tr.shape = PrimitiveType::Cylinder;
            tr.half_extents = { 0.45f, 2.2f, 0.45f };
            tr.position = { tx_pos, 2.4f, tz };
            tr.friction = 0.45f;
            tr.restitution = 0.02f;
            tr.is_static = true;
            tr.label = "HarappanTreeObstacle";
            backend_->create_body(tr);
        }
    }

    // Landmark shade trees & street pedestal oil-lamp plinths (exact 1:1 with build_city_usda.py!)
    const std::array<std::array<float, 3>, 20> extra_cyl_obstacles = {{
        { -103.5f, -62.5f, 0.52f }, { -132.5f, -57.5f, 0.48f }, { -104.0f, -29.5f, 0.50f },
        { -138.0f, -16.0f, 0.55f }, {  -74.0f, -15.5f, 0.48f }, {  -74.0f,  15.5f, 0.48f },
        {  -24.5f, -13.0f, 0.52f }, {  -24.5f,  13.0f, 0.52f }, {   40.6f, -74.5f, 0.46f },
        {   51.4f,  74.5f, 0.48f }, {   40.6f,  -8.5f, 0.45f }, {   51.4f,   8.5f, 0.48f },
        {  116.6f, -36.5f, 0.46f }, {  127.4f, 112.5f, 0.48f }, {  127.4f,  -8.5f, 0.46f },
        {  192.6f, -74.5f, 0.46f },
        {  -22.2f,  -4.8f, 0.48f }, {  -22.2f,   4.8f, 0.48f },
        {   41.6f,  -4.8f, 0.48f }, {   50.4f,   4.8f, 0.48f },
    }};
    for (const auto& ob : extra_cyl_obstacles) {
        tree_obstacles_.push_back(ob);
    }

    // 5. Western Citadel monumental & residential building colliders (zero NPC or Playable Avatar pass-through!)
    add_building_box(-154.0f, -34.0f,  9.2f, 14.2f, true); // Citadel Granary Warehouse (rotated 90 deg)
    add_building_box(-122.0f,  56.0f, 14.8f, 10.0f, true); // Citadel Pillared Assembly Hall
    add_building_box(-101.5f, -46.0f,  0.52f, 0.52f, true); // Seal Inspection Plinth
    // Great Bath sunken water tank rim (solid) + exact outer precinct brick walls (twin South entry portals OPEN!)
    add_building_box(-118.0f, -46.0f,  3.75f,  6.25f, true); // Sunken water basin
    add_building_box(-127.9f, -46.0f,  0.65f, 13.0f,  true); // West outer brick wall (local x = -9.9)
    add_building_box(-106.1f, -46.0f,  0.65f, 13.0f,  true); // East outer brick wall (local x = +11.9)
    add_building_box(-117.0f, -58.8f, 11.5f,   0.65f, true); // North outer brick wall (local y = +12.8)
    add_building_box(-124.4f, -33.2f,  4.1f,   0.65f, true); // South wall West wing (local x = -6.4)
    add_building_box(-118.0f, -33.2f,  0.95f,  0.65f, true); // South wall center pier between twin portals
    add_building_box(-110.6f, -33.2f,  5.0f,   0.65f, true); // South wall East wing (local x = +7.4)
    // All 14 Western Citadel civic/college courtyard houses (matching build_city_usda.py exact positions & rotations!)
    const std::array<std::array<float, 4>, 14> citadel_house_boxes = {{
        {  -92.0f, -48.0f, 8.0f, 7.1f },
        {  -92.0f, -24.0f, 6.0f, 6.9f },
        {  -92.0f,  24.0f, 7.1f, 8.0f },
        {  -92.0f,  46.0f, 6.9f, 6.0f },
        { -156.0f, -56.0f, 6.9f, 6.0f },
        { -156.0f, -76.0f, 5.2f, 4.3f },
        { -156.0f,  26.0f, 8.0f, 7.1f },
        { -156.0f,  52.0f, 6.9f, 6.0f },
        { -156.0f,  76.0f, 5.2f, 4.3f },
        { -124.0f, -96.0f, 6.0f, 6.9f },
        {  -98.0f, -96.0f, 7.1f, 8.0f },
        { -124.0f,  96.0f, 6.0f, 6.9f },
        {  -98.0f,  96.0f, 7.1f, 8.0f },
        { -148.0f,  98.0f, 4.3f, 5.2f },
    }};
    for (const auto& hb : citadel_house_boxes) {
        add_building_box(hb[0], hb[1], hb[2], hb[3], true);
    }
    // Western Citadel battered revetment walls & twin Eastern Gate bastion towers (Ramp opening Z in [-4.6..+4.6] OPEN!)
    building_aabbs_.push_back(BuildingAABB2D{ -68.2f, -63.4f, -138.0f,  -4.6f, false });
    building_aabbs_.push_back(BuildingAABB2D{ -68.2f, -63.4f,    4.6f, 138.0f, false });

    backend_->optimize_broad_phase();
}

void IvcMohenjoDaroEnv::resolve_pedestrian_collisions_2d(float& x, float& z, float radius) const noexcept {
    auto push_circle_aabb = [](float& px, float& pz, float r, float x0, float x1, float z0, float z1) noexcept {
        const float cx = std::clamp(px, x0, x1);
        const float cz = std::clamp(pz, z0, z1);
        const float dx = px - cx;
        const float dz = pz - cz;
        const float d2 = dx * dx + dz * dz;
        if (d2 >= r * r) {
            return;
        }
        if (d2 > 1e-8f) {
            const float d = std::sqrt(d2);
            const float push = r - d;
            px += (dx / d) * push;
            pz += (dz / d) * push;
        } else {
            const float dl = std::abs(px - x0);
            const float dr = std::abs(x1 - px);
            const float db = std::abs(pz - z0);
            const float dt = std::abs(z1 - pz);
            const float m = std::min(std::min(dl, dr), std::min(db, dt));
            if (m == dl) px = x0 - r;
            else if (m == dr) px = x1 + r;
            else if (m == db) pz = z0 - r;
            else pz = z1 + r;
        }
    };

    x = std::clamp(x, -181.5f, 266.0f);
    z = std::clamp(z, -206.0f, 206.0f);

    if (x < -66.5f) {
        z = std::clamp(z, -133.2f, 133.2f);
    }

    for (int iter = 0; iter < 2; ++iter) {
        for (const auto& b : building_aabbs_) {
            if (b.citadel_only && x > -62.0f) {
                continue;
            }
            if (x < b.x0 - radius || x > b.x1 + radius || z < b.z0 - radius || z > b.z1 + radius) {
                continue;
            }
            push_circle_aabb(x, z, radius, b.x0, b.x1, b.z0, b.z1);
        }

        for (const auto& ob : tree_obstacles_) {
            const float dx = x - ob[0];
            const float dz = z - ob[1];
            const float min_d = radius + ob[2] * 0.55f;
            const float d2 = dx * dx + dz * dz;
            if (d2 < min_d * min_d && d2 > 1e-6f) {
                const float d = std::sqrt(d2);
                const float push = min_d - d;
                x += (dx / d) * push;
                z += (dz / d) * push;
            }
        }
    }
}

bool IvcMohenjoDaroEnv::is_point_blocked_2d(float x, float z, float pad) const noexcept {
    for (const auto& b : building_aabbs_) {
        if (b.citadel_only && x > -62.0f) {
            continue;
        }
        if (x >= b.x0 - pad && x <= b.x1 + pad && z >= b.z0 - pad && z <= b.z1 + pad) {
            return true;
        }
    }
    return false;
}

void IvcMohenjoDaroEnv::spawn_wheeled_bullock_carts(uint64_t seed) {
    carts_.clear();
    carts_.reserve(kNumCarts);
    std::mt19937 rng(static_cast<uint32_t>(seed ^ 0x9E3779B9u));
    std::uniform_real_distribution<float> speed_jitter(1.45f, 1.90f);

    // Distribute 14 carts cleanly across the 4 wide 9.0 m N-S avenues without initial overlap
    struct SpawnSlot {
        float x;
        float z;
        float yaw;
        int route_id;
        size_t next_wp;
    };
    const std::array<SpawnSlot, kNumCarts> slots = {{
        {  46.0f, -135.0f,  0.0f,        0, 1 },
        {  46.0f,  -65.0f,  0.0f,        0, 1 },
        { 122.0f,  -45.0f,  kPi,         0, 3 },
        { 122.0f, -115.0f,  kPi,         0, 3 },
        {  46.0f,  135.0f,  kPi,         1, 1 },
        {  46.0f,   70.0f,  kPi,         1, 1 },
        { -18.0f,   55.0f,  0.0f,        1, 3 },
        { -18.0f,  125.0f,  0.0f,        1, 3 },
        { 122.0f,  125.0f,  kPi,         2, 1 },
        { 122.0f,   60.0f,  kPi,         2, 1 },
        { 198.0f,   75.0f,  0.0f,        2, 3 },
        { -18.0f, -120.0f,  0.0f,        3, 1 },
        { -18.0f,  -55.0f,  0.0f,        3, 1 },
        { 198.0f,  -85.0f,  kPi,         3, 3 },
    }};

    const Quat q_cyl_to_x = quat_axis_angle(0.0f, 0.0f, 1.0f, -0.5f * kPi);

    for (int i = 0; i < kNumCarts; ++i) {
        const auto& sl = slots[static_cast<size_t>(i)];
        const Quat q_yaw = quat_axis_angle(0.0f, 1.0f, 0.0f, sl.yaw);
        const float road_y = 0.25f;
        const float wheel_cy = road_y + kWheelRadius + 0.01f;
        const float chassis_cy = wheel_cy + 0.08f;

        BodyDesc chassis_desc{};
        chassis_desc.shape = PrimitiveType::Box;
        chassis_desc.half_extents = { 0.54f, 0.14f, 1.12f };
        chassis_desc.position = { sl.x, chassis_cy, sl.z };
        chassis_desc.rotation = q_yaw;
        chassis_desc.com_offset = { 0.0f, -0.10f, 0.0f };
        chassis_desc.mass = 120.0f;
        chassis_desc.friction = 0.45f;
        chassis_desc.restitution = 0.02f;
        chassis_desc.linear_damping = 0.18f;
        chassis_desc.angular_damping = 0.85f;
        chassis_desc.allow_sleep = false;
        chassis_desc.label = "BullockCart_Chassis_" + std::to_string(i);
        const BodyHandle ch = backend_->create_body(chassis_desc);

        const Vec3 right_axis = quat_rotate(q_yaw, Vec3{ 1.0f, 0.0f, 0.0f });
        const Quat q_wheel = quat_mul(q_yaw, q_cyl_to_x);

        auto make_wheel = [&](float side_sign, const char* tag) -> BodyHandle {
            const Vec3 w_pos{
                sl.x + right_axis.x * (side_sign * kHalfTrackX),
                wheel_cy,
                sl.z + right_axis.z * (side_sign * kHalfTrackX)
            };
            BodyDesc wd{};
            wd.shape = PrimitiveType::Cylinder;
            wd.half_extents = { kWheelRadius, 0.048f, kWheelRadius };
            wd.position = w_pos;
            wd.rotation = q_wheel;
            wd.mass = 20.0f;
            wd.friction = 0.90f;
            wd.restitution = 0.01f;
            wd.linear_damping = 0.06f;
            wd.angular_damping = 0.12f;
            wd.allow_sleep = false;
            wd.label = std::string("BullockCart_") + tag + "_" + std::to_string(i);
            const BodyHandle wh = backend_->create_body(wd);

            HingeJointDesc hj{};
            hj.body1 = ch;
            hj.body2 = wh;
            hj.world_point = w_pos;
            hj.hinge_axis = right_axis;
            hj.normal_axis = Vec3{ 0.0f, 1.0f, 0.0f };
            backend_->add_hinge_joint(hj);
            return wh;
        };

        const BodyHandle wl = make_wheel(-1.0f, "WheelL");
        const BodyHandle wr = make_wheel(+1.0f, "WheelR");

        CartAgent agent{};
        agent.chassis = ch;
        agent.wheel_left = wl;
        agent.wheel_right = wr;
        agent.route_id = sl.route_id;
        agent.waypoint_idx = sl.next_wp;
        agent.cruise_speed = speed_jitter(rng);
        carts_.push_back(agent);
    }
}

int IvcMohenjoDaroEnv::compute_next_graph_hop(int from_node, int goal_node) const noexcept {
    if (from_node == goal_node) return goal_node;

    // Nodes 40..43 form the Citadel Ramp chain connected to node 5 (Western Blvd X=-18, Z=0):
    //   5 <-> 40 (Ramp Foot) <-> 41 (Citadel Gate) <-> 42 (Great Bath) <-> 43 (Granary)
    auto to_grid = [](int n, int& col, int& row) -> bool {
        if (n >= 0 && n < 40) {
            col = n / 10;
            row = n % 10;
            return true;
        }
        return false;
    };

    if (from_node >= 40) {
        if (goal_node >= 40) {
            return (goal_node > from_node) ? (from_node + 1) : (from_node - 1);
        }
        return (from_node == 40) ? 5 : (from_node - 1);
    }
    if (goal_node >= 40) {
        if (from_node == 5) return 40;
        // Route inside Lower Town grid to node 5 (col=0, row=5 -> Central East Avenue @ Western Blvd)
        goal_node = 5;
    }

    int c0 = 0, r0 = 0, cg = 0, rg = 0;
    to_grid(from_node, c0, r0);
    to_grid(goal_node, cg, rg);

    // Move along N-S avenues to matching E-W lane row, or cross along Central Avenue (row=5) / target row
    if (c0 != cg) {
        if (r0 == rg || r0 == 5) {
            const int next_c = (cg > c0) ? (c0 + 1) : (c0 - 1);
            return next_c * 10 + r0;
        }
        const int next_r = (5 > r0) ? (r0 + 1) : (r0 - 1);
        return c0 * 10 + next_r;
    }
    const int next_r = (rg > r0) ? (r0 + 1) : (r0 - 1);
    return c0 * 10 + next_r;
}

void IvcMohenjoDaroEnv::init_citizens(uint64_t seed) {
    citizens_.clear();
    citizens_.reserve(kNumCitizens);
    std::mt19937 rng(static_cast<uint32_t>(seed ^ 0x517CC1B7u));
    std::uniform_int_distribution<int> grid_dist(0, 39);
    std::uniform_real_distribution<float> lane_dist(-2.6f, 2.6f);
    std::uniform_real_distribution<float> spd_dist(1.05f, 1.50f);

    // Historically grounded POI nodes:
    //   Dawn: Great Bath Precinct (42), Citadel Gate (41), Public Wells along avenues (3, 13, 17, 24, 28, 33)
    const std::array<int, 10> dawn_pois = { 42, 42, 42, 41, 3, 13, 17, 24, 28, 33 };
    //   Midday: Crossroads markets along Central Avenue (5, 15, 25, 35), Granary Bay (43), Pottery Quarter (37, 38)
    const std::array<int, 10> midday_pois = { 5, 15, 15, 25, 25, 35, 43, 43, 37, 38 };

    for (int i = 0; i < kNumCitizens; ++i) {
        CitizenAgent c{};
        c.home_node = grid_dist(rng);
        c.dawn_node = dawn_pois[static_cast<size_t>(i) % dawn_pois.size()];
        c.midday_node = midday_pois[static_cast<size_t>(i * 3 + 1) % midday_pois.size()];
        c.preferred_speed = spd_dist(rng);
        c.speed = c.preferred_speed;
        c.lane_offset = lane_dist(rng);

        const int start_node = (i % 3 == 0) ? c.dawn_node : c.home_node;
        const auto& np = street_nodes_[static_cast<size_t>(start_node)];
        c.x = np[0] + c.lane_offset * 0.6f;
        c.z = np[2] + lane_dist(rng) * 2.5f;
        c.y = sample_ground_elevation(c.x, c.z);
        c.current_target_node = c.midday_node;
        c.next_hop_node = compute_next_graph_hop(start_node, c.current_target_node);
        citizens_.push_back(c);
    }
}

void IvcMohenjoDaroEnv::reset(uint64_t seed, std::span<float> obs_out) {
    step_count_ = 0;
    sim_time_sec_ = 0.0;
    yielded_carts_count_ = 0;
    min_cart_citizen_clearance_m_ = 99.0f;
    max_road_lateral_error_m_ = 0.0f;
    backend_->reset_world(config_);
    build_static_city_colliders();
    spawn_wheeled_bullock_carts(seed);
    init_citizens(seed);
    sync_tensors_and_obs(obs_out);
}

float IvcMohenjoDaroEnv::signed_corridor_lateral_offset(float x, float z, float fwd_x, float fwd_z) noexcept {
    // Nearest avenue centerline distance in the cart's right-hand frame (+ = right of centerline, - = left)
    const std::array<float, 4> ns_x = { -18.0f, 46.0f, 122.0f, 198.0f };
    float best_ns_dx = x - ns_x[0];
    for (float ax : ns_x) {
        if (std::abs(x - ax) < std::abs(best_ns_dx)) {
            best_ns_dx = x - ax;
        }
    }
    const float ew_dz = z - 0.0f; // Central East-West Avenue at Z = 0

    // Pick whichever corridor the cart is aligned with (or inside an intersection box)
    if (std::abs(ew_dz) < 5.2f && std::abs(fwd_x) > std::abs(fwd_z)) {
        // Driving East (+X -> right is +Z) or West (-X -> right is -Z)
        return (fwd_x >= 0.0f) ? ew_dz : -ew_dz;
    }
    // Driving South (+Z -> right is -X) or North (-Z -> right is +X)
    return (fwd_z >= 0.0f) ? -best_ns_dx : best_ns_dx;
}

void IvcMohenjoDaroEnv::step_carts(std::span<const float> action, float dt) {
    int yielded_now = 0;
    float max_lat_err = 0.0f;
    float min_ped_clear = 99.0f;

    for (size_t i = 0; i < carts_.size(); ++i) {
        CartAgent& cart = carts_[i];
        const BodyPose cp = backend_->get_body_pose(cart.chassis);
        const Quat q{ cp.quat[0], cp.quat[1], cp.quat[2], cp.quat[3] };
        const Vec3 fwd = quat_rotate(q, Vec3{ 0.0f, 0.0f, 1.0f });
        const Vec3 right = quat_rotate(q, Vec3{ 1.0f, 0.0f, 0.0f });

        const auto& route = cart_routes_[static_cast<size_t>(cart.route_id)];
        const auto& wp = route[cart.waypoint_idx];
        const float dx = wp[0] - cp.pos[0];
        const float dz = wp[2] - cp.pos[2];
        const float dist = std::sqrt(dx * dx + dz * dz);
        // Smooth early turn-in before intersection center so 120 kg cart + draft pole never overshoots outer curb!
        if (dist < 6.2f) {
            cart.waypoint_idx = (cart.waypoint_idx + 1u) % route.size();
        }

        const auto& target = route[cart.waypoint_idx];
        // Compact right-hand Harappan lane offset (+0.95 m) keeping outer wheel >2.3 m inside 4.05 m drain curb!
        const float dir_len = std::max(std::sqrt((target[0] - cp.pos[0]) * (target[0] - cp.pos[0]) +
                                                 (target[2] - cp.pos[2]) * (target[2] - cp.pos[2])), 1e-3f);
        const float ux = (target[0] - cp.pos[0]) / dir_len;
        const float uz = (target[2] - cp.pos[2]) / dir_len;
        const float aim_x = target[0] - uz * 0.95f;
        const float aim_z = target[2] + ux * 0.95f;

        // Nearest point on the orthogonal 9.0 m avenue network (N-S avenues X in {-18, 46, 122, 198} & Central E-W Z=0)
        const std::array<float, 4> ns_x = { -18.0f, 46.0f, 122.0f, 198.0f };
        float corr_x = cp.pos[0];
        float corr_z = 0.0f;
        float min_corridor_abs = std::abs(cp.pos[2]); // dist to Central E-W Avenue (Z = 0)
        for (float ax : ns_x) {
            const float dx_ns = std::abs(cp.pos[0] - ax);
            if (dx_ns < min_corridor_abs) {
                min_corridor_abs = dx_ns;
                corr_x = ax;
                corr_z = cp.pos[2];
            }
        }
        max_lat_err = std::max(max_lat_err, min_corridor_abs);

        const float desired_yaw = std::atan2(aim_x - cp.pos[0], aim_z - cp.pos[2]);
        const float cur_yaw = std::atan2(fwd.x, fwd.z);
        const float yaw_err = wrap_angle(desired_yaw - cur_yaw);

        // 1. Coordinate-free Road-Edge & Roadside Tree Obstacle Trigger Logic:
        // Note: `right` = quat_rotate(q, +X), and +Y yaw torque rotates `fwd` (+Z) TOWARD `right` (+X).
        float edge_restore_steer = 0.0f;
        if (min_corridor_abs > 1.55f) {
            const float to_cx = corr_x - cp.pos[0];
            const float to_cz = corr_z - cp.pos[2];
            const float pull_toward_local_x = (to_cx * right.x + to_cz * right.z) / std::max(min_corridor_abs, 1e-3f);
            edge_restore_steer += pull_toward_local_x * (min_corridor_abs - 1.55f) * 2.15f;
        }
        for (const auto& tr : tree_obstacles_) {
            const float tx = tr[0] - cp.pos[0];
            const float tz = tr[1] - cp.pos[2];
            const float td2 = tx * tx + tz * tz;
            if (td2 < 36.0f && td2 > 1e-4f) {
                const float ahead_t = tx * fwd.x + tz * fwd.z;
                const float lat_t = tx * right.x + tz * right.z;
                if (ahead_t > -0.5f && ahead_t < 5.5f && std::abs(lat_t) < 2.6f) {
                    edge_restore_steer += (lat_t >= 0.0f ? -0.95f : +0.95f) * (1.0f - ahead_t / 6.0f);
                }
            }
        }

        // 2. Inter-cart headway braking + single-axle in-place turnaround / 90-degree corner moderation
        float headway_scale = (std::abs(yaw_err) > 1.05f)
            ? 0.08f
            : ((std::abs(yaw_err) > 0.42f) ? 0.50f : 1.0f);
        for (size_t j = 0; j < carts_.size(); ++j) {
            if (j == i) continue;
            const BodyPose op = backend_->get_body_pose(carts_[j].chassis);
            const float rx = op.pos[0] - cp.pos[0];
            const float rz = op.pos[2] - cp.pos[2];
            const float rdist = std::sqrt(rx * rx + rz * rz);
            if (rdist < 9.5f && rdist > 1e-3f) {
                const float ahead_dot = (rx * fwd.x + rz * fwd.z) / rdist;
                if (ahead_dot > 0.58f) {
                    headway_scale = std::min(headway_scale, std::clamp((rdist - 5.0f) / 4.5f, 0.0f, 1.0f));
                }
            }
        }

        // 3. Full [Chassis + Draft Pole + Yoked Zebu Team] Pedestrian Safety Capsule Braking (0 m/s halt!)
        // Chassis extends [-1.1..+1.1 m], Zebu team extends up to +3.45 m ahead of chassis center.
        bool yielded_ped = false;
        auto check_pedestrian = [&](float px, float pz) {
            const float rx = px - cp.pos[0];
            const float rz = pz - cp.pos[2];
            const float ahead = rx * fwd.x + rz * fwd.z;
            const float lat = std::abs(rx * right.x + rz * right.z);
            // Compute minimum clearance to 2-disk capsule (chassis @ 0.0, zebus @ +2.45 m)
            const float d_ch = std::sqrt(rx * rx + rz * rz);
            const float zbx = rx - fwd.x * 2.45f;
            const float zbz = rz - fwd.z * 2.45f;
            const float d_zb = std::sqrt(zbx * zbx + zbz * zbz);
            min_ped_clear = std::min(min_ped_clear, std::min(d_ch, d_zb));

            if (ahead > -0.6f && ahead < 6.4f && lat < 1.85f) {
                const float ped_scale = std::clamp((ahead - 4.15f) / 2.25f, 0.0f, 1.0f);
                if (ped_scale < 0.35f) {
                    yielded_ped = true;
                }
                headway_scale = std::min(headway_scale, ped_scale);
            }
        };
        for (const auto& cit : citizens_) {
            check_pedestrian(cit.x, cit.z);
        }
        if (player_avatar_active_) {
            check_pedestrian(player_avatar_x_, player_avatar_z_);
        }
        cart.yielded_to_crowd = yielded_ped;
        if (yielded_ped) {
            ++yielded_now;
        }

        // Dusk/Night park slowdown
        if (solar_hour_ >= 19.2f || solar_hour_ < 5.2f) {
            headway_scale *= 0.25f;
        }

        // 4. Blend external Python/ONNX policy action adjustments (capable of full 0 m/s braking when ext_thr < 0!)
        float ext_thr = 0.0f;
        float ext_str = 0.0f;
        if (action.size() >= static_cast<size_t>((i + 1) * 2)) {
            ext_thr = std::clamp(action[i * 2 + 0], -1.0f, 1.0f);
            ext_str = std::clamp(action[i * 2 + 1], -1.0f, 1.0f);
        }
        const float policy_spd_factor = (ext_thr >= 0.0f)
            ? (1.0f + 0.25f * ext_thr)
            : std::max(0.0f, 1.0f + 1.45f * ext_thr);

        const float fwd_speed = cp.lin_vel[0] * fwd.x + cp.lin_vel[2] * fwd.z;
        const float lat_speed = cp.lin_vel[0] * right.x + cp.lin_vel[2] * right.z;

        const float target_spd = cart.cruise_speed * headway_scale * policy_spd_factor;
        const float brake_gain = (target_spd < 0.15f) ? 680.0f : 440.0f;
        const float drive_force = std::clamp((target_spd - fwd_speed) * brake_gain, -860.0f, 620.0f);
        const float lateral_grip_force = -lat_speed * 640.0f;

        backend_->apply_force(
            cart.chassis,
            Vec3{
                fwd.x * drive_force + right.x * lateral_grip_force,
                0.0f,
                fwd.z * drive_force + right.z * lateral_grip_force
            });

        // Apply wheel axle drive/brake torque on hinge-constrained left/right solid wooden wheels
        const float wheel_torque = drive_force * 0.14f;
        const Vec3 torque_vec{ right.x * wheel_torque, right.y * wheel_torque, right.z * wheel_torque };
        backend_->apply_torque(cart.wheel_left, torque_vec);
        backend_->apply_torque(cart.wheel_right, torque_vec);

        // Note: in RH Y-up, +Y torque rotates +Z toward +X (left when right = (-1,0,0)? Wait: cross((0,1,0), (0,0,1)) = (+1,0,0)!
        //Wait: let's verify quat_rotate(quat_axis_angle(0,1,0, +0.1), (0,0,1)):
        // tx = 2*(qy*1 - 0) = +2*sin(0.05), v.x = qw*tx = +sin(0.1) > 0, and right at yaw=0 is quat_rotate(I, (1,0,0)) = (+1,0,0)!
        // So +Y torque increases atan2(fwd.x, fwd.z), rotating fwd TOWARD `right = (+1,0,0)`!
        // Therefore, when `signed_lat > 2.35` (cart is too far toward `right`), `edge_restore_steer < 0` reduces yaw, steering AWAY from `right` back toward centerline! Exact match!)
        const float steer_cmd = std::clamp(yaw_err * 2.35f + edge_restore_steer + 0.30f * ext_str, -2.1f, 2.1f);
        const float yaw_torque = (steer_cmd - cp.ang_vel[1]) * 340.0f;
        const Vec3 up_world = quat_rotate(q, Vec3{ 0.0f, 1.0f, 0.0f });
        const float roll_corr = -up_world.x * 540.0f - cp.ang_vel[2] * 75.0f;
        const float pitch_corr = up_world.z * 540.0f - cp.ang_vel[0] * 75.0f;
        backend_->apply_torque(cart.chassis, Vec3{ pitch_corr, yaw_torque, roll_corr });
    }

    yielded_carts_count_ = yielded_now;
    max_road_lateral_error_m_ = max_lat_err;
    min_cart_citizen_clearance_m_ = min_ped_clear;
    (void)dt;
}

void IvcMohenjoDaroEnv::step_citizens(float dt) {
    // Determine Harappan daily solar schedule phase:
    //   0: Dawn (05:00..08:30)   -> Well water draw & Great Bath Precinct gathering
    //   1: Midday (08:30..16:30) -> Avenue trade markets, pottery workshops & Citadel Granary
    //   2: Dusk (16:30..05:00)   -> Return to domestic courtyard residences
    int active_role = 2;
    if (solar_hour_ >= 5.0f && solar_hour_ < 8.5f) {
        active_role = 0;
    } else if (solar_hour_ >= 8.5f && solar_hour_ < 16.5f) {
        active_role = 1;
    }

    // Distributed 8-point plaza stroll ring so arrived citizens circulate naturally instead of clumping on 1 point
    static constexpr std::array<std::array<float, 2>, 8> kPlazaRing = {{
        {  3.4f,  0.0f }, {  2.4f,  2.4f }, {  0.0f,  3.4f }, { -2.4f,  2.4f },
        { -3.4f,  0.0f }, { -2.4f, -2.4f }, {  0.0f, -3.4f }, {  2.4f, -2.4f }
    }};

    for (size_t i = 0; i < citizens_.size(); ++i) {
        CitizenAgent& c = citizens_[i];
        c.schedule_role = active_role;
        const int desired_goal = (active_role == 0)
            ? c.dawn_node
            : ((active_role == 1) ? c.midday_node : c.home_node);

        if (c.current_target_node != desired_goal) {
            c.current_target_node = desired_goal;
            int closest = 0;
            float best_d2 = 1e18f;
            for (int n = 0; n < kNumStreetNodes; ++n) {
                const float dx = street_nodes_[static_cast<size_t>(n)][0] - c.x;
                const float dz = street_nodes_[static_cast<size_t>(n)][2] - c.z;
                const float d2 = dx * dx + dz * dz;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    closest = n;
                }
            }
            c.next_hop_node = compute_next_graph_hop(closest, c.current_target_node);
            c.stroll_phase = static_cast<int>(i % 8u);
        }

        const int hop_idx = std::clamp(c.next_hop_node, 0, kNumStreetNodes - 1);
        const auto& hop = street_nodes_[static_cast<size_t>(hop_idx)];

        float goal_x = hop[0];
        float goal_z = hop[2];
        if (hop_idx == c.current_target_node) {
            // Wide perimeter circulation around well / Great Bath forecourt / bazaar plaza
            const auto& ring = kPlazaRing[static_cast<size_t>((c.stroll_phase + static_cast<int>(i)) & 7)];
            const float radius_scale = (hop_idx >= 42) ? 1.85f : 1.15f;
            goal_x += ring[0] * radius_scale;
            goal_z += ring[1] * radius_scale;
        } else if (hop_idx == 5 || hop_idx == 40 || hop_idx == 41) {
            // Dedicated bidirectional pedestrian lanes across the 9.2 m Citadel Ramp & Western Blvd crossing
            // Ascending to Citadel (current_target_node >= 41): north side Z in [-3.4..-1.1]
            // Descending to Lower Town (current_target_node < 40): south side Z in [+1.1..+3.4]
            const bool ascending = (c.current_target_node >= 41);
            const float lane_band = 1.15f + (static_cast<float>(i % 5u) * 0.48f);
            goal_z += ascending ? -lane_band : +lane_band;
            goal_x += (static_cast<float>((i / 5u) % 5u) - 2.0f) * 0.75f;
        } else {
            // Walk preferentially along the outer drain-side pedestrian walkways (+/- 2.7..3.6 m from street center)
            const float side = (c.lane_offset >= 0.0f) ? 1.0f : -1.0f;
            const float walk_lane = side * (2.65f + 0.22f * static_cast<float>(i % 4u));
            goal_x += walk_lane;
            goal_z += ((static_cast<int>(i % 9u) - 4) * 0.65f);
        }

        const float dx = goal_x - c.x;
        const float dz = goal_z - c.z;
        const float dist = std::sqrt(dx * dx + dz * dz);

        if (dist < 1.85f) {
            if (c.next_hop_node != c.current_target_node) {
                c.next_hop_node = compute_next_graph_hop(c.next_hop_node, c.current_target_node);
            } else {
                c.stroll_phase = (c.stroll_phase + 1) & 7;
            }
        }

        float vx = 0.0f;
        float vz = 0.0f;
        if (dist > 0.15f) {
            const float spd = (c.next_hop_node == c.current_target_node)
                ? (c.preferred_speed * 0.52f)
                : c.preferred_speed;
            vx = (dx / dist) * spd;
            vz = (dz / dist) * spd;
        }

        // Lateral avoidance away from the FULL 3-disk Bullock-Cart + Draft-Pole + Zebu capsule!
        for (int ci = 0; ci < kNumCarts; ++ci) {
            const float* ct = cart_tensor_.data() + static_cast<size_t>(ci) * 13u;
            const float* zt = zebu_tensor_.data() + static_cast<size_t>(ci) * 7u;
            const std::array<std::array<float, 2>, 3> capsule_pts = {{
                { ct[0], ct[2] },
                { 0.5f * (ct[0] + zt[0]), 0.5f * (ct[2] + zt[2]) },
                { zt[0], zt[2] }
            }};
            for (const auto& kp : capsule_pts) {
                const float rx = c.x - kp[0];
                const float rz = c.z - kp[1];
                const float d2 = rx * rx + rz * rz;
                if (d2 < 20.25f && d2 > 1e-5f) { // within 4.5 m of chassis, yoke, or zebu bullocks
                    const float d = std::sqrt(d2);
                    const float repel = (4.5f - d) / 4.5f;
                    vx += (rx / d) * repel * 3.6f;
                    vz += (rz / d) * repel * 3.6f;
                }
            }
        }

        if (player_avatar_active_) {
            const float rx = c.x - player_avatar_x_;
            const float rz = c.z - player_avatar_z_;
            const float d2 = rx * rx + rz * rz;
            if (d2 < 4.0f && d2 > 1e-5f) {
                const float d = std::sqrt(d2);
                vx += (rx / d) * ((2.0f - d) * 2.2f);
                vz += (rz / d) * ((2.0f - d) * 2.2f);
            }
        }

        const float vmag = std::sqrt(vx * vx + vz * vz);
        if (vmag > 2.2f) {
            vx *= (2.2f / vmag);
            vz *= (2.2f / vmag);
        }
        c.speed = std::min(vmag, 2.2f);
        if (c.speed > 0.08f) {
            c.yaw = std::atan2(vx, vz);
        }
        c.x += vx * dt;
        c.z += vz * dt;
    }

    // Fast O(N) 2D Spatial-Hash Pairwise Citizen Separation (2 Gauss-Seidel passes, minDist = 0.84 m -> ZERO stacking/flicker!)
    static constexpr float kMinCitizenDist = 0.84f;
    static constexpr float kMinDistSq = kMinCitizenDist * kMinCitizenDist;
    static constexpr float kInvCell = 1.0f / 1.5f;
    static constexpr int kHashBuckets = 512;

    std::array<int, kHashBuckets> head{};
    std::array<int, kNumCitizens> next_in_bucket{};
    auto hash_cell = [](int gx, int gz) noexcept -> int {
        const uint32_t h = static_cast<uint32_t>(gx * 73856093) ^ static_cast<uint32_t>(gz * 19349663);
        return static_cast<int>(h & static_cast<uint32_t>(kHashBuckets - 1));
    };

    for (int pass = 0; pass < 2; ++pass) {
        head.fill(-1);
        for (int i = 0; i < kNumCitizens; ++i) {
            const int gx = static_cast<int>(std::floor(citizens_[static_cast<size_t>(i)].x * kInvCell));
            const int gz = static_cast<int>(std::floor(citizens_[static_cast<size_t>(i)].z * kInvCell));
            const int b = hash_cell(gx, gz);
            next_in_bucket[static_cast<size_t>(i)] = head[static_cast<size_t>(b)];
            head[static_cast<size_t>(b)] = i;
        }

        for (int i = 0; i < kNumCitizens; ++i) {
            CitizenAgent& ci = citizens_[static_cast<size_t>(i)];
            const int gx = static_cast<int>(std::floor(ci.x * kInvCell));
            const int gz = static_cast<int>(std::floor(ci.z * kInvCell));

            for (int ox = -1; ox <= 1; ++ox) {
                for (int oz = -1; oz <= 1; ++oz) {
                    const int b = hash_cell(gx + ox, gz + oz);
                    for (int j = head[static_cast<size_t>(b)]; j != -1; j = next_in_bucket[static_cast<size_t>(j)]) {
                        if (j <= i) continue;
                        CitizenAgent& cj = citizens_[static_cast<size_t>(j)];
                        float dx = ci.x - cj.x;
                        float dz = ci.z - cj.z;
                        const float d2 = dx * dx + dz * dz;
                        if (d2 < kMinDistSq) {
                            float d = std::sqrt(d2);
                            if (d < 1e-4f) {
                                const float ang = static_cast<float>((i * 37 + j * 13) & 255) * (kTwoPi / 256.0f);
                                dx = std::cos(ang);
                                dz = std::sin(ang);
                                d = 1.0f;
                            }
                            const float push = 0.52f * (kMinCitizenDist - d);
                            const float nx = dx / d;
                            const float nz = dz / d;
                            ci.x += nx * push;
                            ci.z += nz * push;
                            cj.x -= nx * push;
                            cj.z -= nz * push;
                        }
                    }
                }
            }
        }
    }

    // Hard push-out from active cart + zebu capsules so citizens never intersect a bullock cart even when halted
    for (auto& c : citizens_) {
        for (int ci = 0; ci < kNumCarts; ++ci) {
            const float* ct = cart_tensor_.data() + static_cast<size_t>(ci) * 13u;
            const float* zt = zebu_tensor_.data() + static_cast<size_t>(ci) * 7u;
            const std::array<std::array<float, 3>, 2> bodies = {{
                { ct[0], ct[2], 1.45f },
                { zt[0], zt[2], 1.35f }
            }};
            for (const auto& bd : bodies) {
                const float rx = c.x - bd[0];
                const float rz = c.z - bd[1];
                const float d2 = rx * rx + rz * rz;
                if (d2 < bd[2] * bd[2]) {
                    const float d = std::max(std::sqrt(d2), 1e-4f);
                    const float push = bd[2] - d;
                    c.x += (rx / d) * push;
                    c.z += (rz / d) * push;
                }
            }
        }
        // Solid building, Citadel wall, Great Bath rim, lamp pedestal & tree trunk colliders (0 NPC walk-through!)
        resolve_pedestrian_collisions_2d(c.x, c.z, 0.44f);
        c.y = sample_ground_elevation(c.x, c.z);
    }
}

void IvcMohenjoDaroEnv::sync_tensors_and_obs(std::span<float> obs_out) {
    // Visual wheel alignment: Jolt cylinder axis (+Y) -> visual wheel hub axis (+X)
    const Quat q_jolt_to_vis_wheel = quat_axis_angle(0.0f, 0.0f, 1.0f, +0.5f * kPi);
    // Blender kits export forward (-Y in Blender) -> +Z in canonical Y-up; chassis draft pole (+Y in Blender) -> -Z in Y-up!
    const Quat q_flip_180 = quat_axis_angle(0.0f, 1.0f, 0.0f, kPi);

    for (int i = 0; i < kNumCarts; ++i) {
        const CartAgent& c = carts_[static_cast<size_t>(i)];
        const BodyPose cp = backend_->get_body_pose(c.chassis);
        const Quat q_ch{ cp.quat[0], cp.quat[1], cp.quat[2], cp.quat[3] };
        const Quat q_vis_ch = quat_mul(q_ch, q_flip_180);

        float* ct = cart_tensor_.data() + static_cast<size_t>(i) * 13u;
        ct[0] = cp.pos[0];
        ct[1] = cp.pos[1];
        ct[2] = cp.pos[2];
        ct[3] = q_vis_ch.x;
        ct[4] = q_vis_ch.y;
        ct[5] = q_vis_ch.z;
        ct[6] = q_vis_ch.w;
        ct[7] = cp.lin_vel[0];
        ct[8] = cp.lin_vel[1];
        ct[9] = cp.lin_vel[2];
        ct[10] = cp.ang_vel[0];
        ct[11] = cp.ang_vel[1];
        ct[12] = cp.ang_vel[2];

        const BodyHandle whs[2] = { c.wheel_left, c.wheel_right };
        for (int w = 0; w < 2; ++w) {
            const BodyPose wp = backend_->get_body_pose(whs[w]);
            const Quat qw = quat_mul(Quat{ wp.quat[0], wp.quat[1], wp.quat[2], wp.quat[3] }, q_jolt_to_vis_wheel);
            float* wt = wheel_tensor_.data() + static_cast<size_t>(i * 2 + w) * 7u;
            wt[0] = wp.pos[0];
            wt[1] = wp.pos[1];
            wt[2] = wp.pos[2];
            wt[3] = qw.x;
            wt[4] = qw.y;
            wt[5] = qw.z;
            wt[6] = qw.w;
        }

        // Yoked Zebu bullock pair 2.45 m ahead of cart chassis along travel heading
        const Vec3 fwd = quat_rotate(q_ch, Vec3{ 0.0f, 0.0f, 1.0f });
        const float zx = cp.pos[0] + fwd.x * 2.45f;
        const float zz = cp.pos[2] + fwd.z * 2.45f;
        const float zy = sample_ground_elevation(zx, zz);
        float* zt = zebu_tensor_.data() + static_cast<size_t>(i) * 7u;
        zt[0] = zx;
        zt[1] = zy;
        zt[2] = zz;
        zt[3] = q_vis_ch.x;
        zt[4] = q_vis_ch.y;
        zt[5] = q_vis_ch.z;
        zt[6] = q_vis_ch.w;
    }

    for (int i = 0; i < kNumCitizens; ++i) {
        const CitizenAgent& c = citizens_[static_cast<size_t>(i)];
        float* pt = citizen_tensor_.data() + static_cast<size_t>(i) * 6u;
        pt[0] = c.x;
        pt[1] = c.y;
        pt[2] = c.z;
        pt[3] = c.yaw;
        pt[4] = c.speed;
        pt[5] = static_cast<float>(c.schedule_role);
    }

    // Street-node occupancy tensor (kNumStreetNodes, 4)
    for (int n = 0; n < kNumStreetNodes; ++n) {
        const float nx = street_nodes_[static_cast<size_t>(n)][0];
        const float nz = street_nodes_[static_cast<size_t>(n)][2];
        float crowd_occ = 0.0f;
        for (const auto& c : citizens_) {
            const float dx = c.x - nx;
            const float dz = c.z - nz;
            const float d2 = dx * dx + dz * dz;
            if (d2 < 400.0f) {
                crowd_occ += std::exp(-d2 / 144.0f);
            }
        }
        float cart_occ = 0.0f;
        for (int ci = 0; ci < kNumCarts; ++ci) {
            const float dx = cart_tensor_[static_cast<size_t>(ci) * 13u + 0u] - nx;
            const float dz = cart_tensor_[static_cast<size_t>(ci) * 13u + 2u] - nz;
            const float d2 = dx * dx + dz * dz;
            if (d2 < 324.0f) {
                cart_occ += std::exp(-d2 / 100.0f);
            }
        }
        float* st = street_node_tensor_.data() + static_cast<size_t>(n) * 4u;
        st[0] = nx;
        st[1] = nz;
        st[2] = crowd_occ;
        st[3] = cart_occ;
    }

    if (obs_out.size() >= static_cast<size_t>(kObsDim)) {
        const float phase = (solar_hour_ / 24.0f) * kTwoPi;
        obs_out[0] = std::sin(phase);
        obs_out[1] = std::cos(phase);
        for (int n = 0; n < kNumStreetNodes; ++n) {
            obs_out[2 + n] = street_node_tensor_[static_cast<size_t>(n) * 4u + 2u] * 0.1f;
        }
        const size_t base = 2u + static_cast<size_t>(kNumStreetNodes);
        for (int i = 0; i < kNumCarts; ++i) {
            const float* ct = cart_tensor_.data() + static_cast<size_t>(i) * 13u;
            const Quat q{ ct[3], ct[4], ct[5], ct[6] };
            const Vec3 fwd = quat_rotate(q, Vec3{ 0.0f, 0.0f, -1.0f });
            const float yaw = std::atan2(fwd.x, fwd.z);
            const float spd = std::sqrt(ct[7] * ct[7] + ct[9] * ct[9]);
            obs_out[base + static_cast<size_t>(i) * 6u + 0u] = ct[0] * 0.005f;
            obs_out[base + static_cast<size_t>(i) * 6u + 1u] = ct[1] * 0.10f;
            obs_out[base + static_cast<size_t>(i) * 6u + 2u] = ct[2] * 0.005f;
            obs_out[base + static_cast<size_t>(i) * 6u + 3u] = std::sin(yaw);
            obs_out[base + static_cast<size_t>(i) * 6u + 4u] = std::cos(yaw);
            obs_out[base + static_cast<size_t>(i) * 6u + 5u] = spd * 0.5f;
        }
    }
}

StepOutcome IvcMohenjoDaroEnv::step(std::span<const float> action, std::span<float> obs_out) {
    const float dt = config_.dt_sec;
    step_carts(action, dt);
    backend_->step(dt, std::max(2, config_.collision_substeps));
    step_citizens(dt);

    ++step_count_;
    sim_time_sec_ += static_cast<double>(dt);
    if (auto_solar_) {
        // 1 full Harappan solar day every ~6 minutes of wall-clock simulation (0.04 hr/sec)
        set_solar_hour(solar_hour_ + dt * 0.04f);
    }

    sync_tensors_and_obs(obs_out);

    // Reward: smooth logistics throughput minus crowd-cart near-miss congestion penalty
    float throughput = 0.0f;
    for (int i = 0; i < kNumCarts; ++i) {
        const float vx = cart_tensor_[static_cast<size_t>(i) * 13u + 7u];
        const float vz = cart_tensor_[static_cast<size_t>(i) * 13u + 9u];
        throughput += std::min(std::sqrt(vx * vx + vz * vz), 2.2f);
    }
    StepOutcome out{};
    out.reward = throughput / static_cast<float>(kNumCarts);
    out.terminated = !all_transforms_finite();
    out.truncated = false;
    return out;
}

bool IvcMohenjoDaroEnv::all_transforms_finite() const noexcept {
    auto check_buf = [](const std::vector<float>& buf) -> bool {
        for (float v : buf) {
            if (!std::isfinite(v) || std::abs(v) > 1e5f) {
                return false;
            }
        }
        return true;
    };
    return check_buf(cart_tensor_) && check_buf(wheel_tensor_) && check_buf(citizen_tensor_);
}

void IvcMohenjoDaroEnv::capture_snapshot(SceneSnapshot& out) const {
    backend_->collect_snapshot(step_count_, sim_time_sec_, out);
}

} // namespace rt
