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

    // Closed haulage loops along the 9.0 m wide avenues & Central East Avenue (Z = 0)
    cart_routes_ = {
        // Loop 0: First Street <-> Second Street Merchant Grain Circuit
        { { 46.0f, 0.0f, -165.0f }, { 46.0f, 0.0f, 0.0f }, { 122.0f, 0.0f, 0.0f }, { 122.0f, 0.0f, -165.0f } },
        // Loop 1: First Street South <-> Western Citadel Ramp Plaza Circuit
        { { 46.0f, 0.0f, 165.0f }, { 46.0f, 0.0f, 0.0f }, { -18.0f, 0.0f, 0.0f }, { -18.0f, 0.0f, 165.0f } },
        // Loop 2: Second Street <-> Third Street Pottery & River-Dock Logistics Circuit
        { { 122.0f, 0.0f, 160.0f }, { 122.0f, 0.0f, 0.0f }, { 198.0f, 0.0f, 0.0f }, { 198.0f, 0.0f, 160.0f } },
        // Loop 3: Western Boulevard North <-> Third Street North Cross-Town Haulage
        { { -18.0f, 0.0f, -160.0f }, { -18.0f, 0.0f, 0.0f }, { 198.0f, 0.0f, 0.0f }, { 198.0f, 0.0f, -160.0f } },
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
    ramp.half_extents = { 22.2f, 0.45f, 4.8f };
    ramp.position = { -44.5f, 3.65f, 0.0f };
    ramp.rotation = quat_axis_angle(0.0f, 0.0f, 1.0f, -ramp_angle);
    ramp.friction = 0.85f;
    ramp.restitution = 0.02f;
    ramp.is_static = true;
    ramp.label = "EasternCitadelRamp";
    backend_->create_body(ramp);

    // 3. Urban Insulae (36 residential/workshop block colliders bounding the 9.0 m avenues & 3.0 m E-W lanes)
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

    backend_->optimize_broad_phase();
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
    backend_->reset_world(config_);
    build_static_city_colliders();
    spawn_wheeled_bullock_carts(seed);
    init_citizens(seed);
    sync_tensors_and_obs(obs_out);
}

void IvcMohenjoDaroEnv::step_carts(std::span<const float> action, float dt) {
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
        if (dist < 4.8f) {
            cart.waypoint_idx = (cart.waypoint_idx + 1u) % route.size();
        }

        const auto& target = route[cart.waypoint_idx];
        // Right-hand Harappan lane offset (+1.45 m) so opposing bullock carts pass cleanly on 9.0 m avenues!
        const float dir_len = std::max(std::sqrt((target[0] - cp.pos[0]) * (target[0] - cp.pos[0]) +
                                                 (target[2] - cp.pos[2]) * (target[2] - cp.pos[2])), 1e-3f);
        const float ux = (target[0] - cp.pos[0]) / dir_len;
        const float uz = (target[2] - cp.pos[2]) / dir_len;
        // Right-hand normal to (ux, 0, uz) in RH Y-up is (-uz, 0, ux)
        const float aim_x = target[0] - uz * 1.45f;
        const float aim_z = target[2] + ux * 1.45f;

        const float desired_yaw = std::atan2(aim_x - cp.pos[0], aim_z - cp.pos[2]);
        const float cur_yaw = std::atan2(fwd.x, fwd.z);
        const float yaw_err = wrap_angle(desired_yaw - cur_yaw);

        // Inter-cart headway braking
        float headway_scale = 1.0f;
        for (size_t j = 0; j < carts_.size(); ++j) {
            if (j == i) continue;
            const BodyPose op = backend_->get_body_pose(carts_[j].chassis);
            const float rx = op.pos[0] - cp.pos[0];
            const float rz = op.pos[2] - cp.pos[2];
            const float rdist = std::sqrt(rx * rx + rz * rz);
            if (rdist < 8.5f && rdist > 1e-3f) {
                const float ahead_dot = (rx * fwd.x + rz * fwd.z) / rdist;
                if (ahead_dot > 0.65f) {
                    headway_scale = std::min(headway_scale, std::clamp((rdist - 4.2f) / 4.3f, 0.0f, 1.0f));
                }
            }
        }
        // Dusk/Night park slowdown
        if (solar_hour_ >= 19.2f || solar_hour_ < 5.2f) {
            headway_scale *= 0.25f;
        }

        // Blend external Python/ONNX policy action adjustments with pure-pursuit route guidance
        float ext_thr = 0.0f;
        float ext_str = 0.0f;
        if (action.size() >= static_cast<size_t>((i + 1) * 2)) {
            ext_thr = std::clamp(action[i * 2 + 0], -1.0f, 1.0f);
            ext_str = std::clamp(action[i * 2 + 1], -1.0f, 1.0f);
        }

        const float fwd_speed = cp.lin_vel[0] * fwd.x + cp.lin_vel[2] * fwd.z;
        const float lat_speed = cp.lin_vel[0] * right.x + cp.lin_vel[2] * right.z;

        const float target_spd = cart.cruise_speed * headway_scale * (1.0f + 0.25f * ext_thr);
        const float drive_force = std::clamp((target_spd - fwd_speed) * 420.0f, -520.0f, 620.0f);
        const float lateral_grip_force = -lat_speed * 560.0f;

        backend_->apply_force(
            cart.chassis,
            Vec3{
                fwd.x * drive_force + right.x * lateral_grip_force,
                0.0f,
                fwd.z * drive_force + right.z * lateral_grip_force
            });

        // Apply wheel axle drive torque on hinge-constrained left/right solid wooden wheels
        const float wheel_torque = drive_force * 0.14f;
        const Vec3 torque_vec{ right.x * wheel_torque, right.y * wheel_torque, right.z * wheel_torque };
        backend_->apply_torque(cart.wheel_left, torque_vec);
        backend_->apply_torque(cart.wheel_right, torque_vec);

        // Yaw steering + upright roll/pitch stabilization (simulating rigid draft-pole yoke attached to zebu team)
        const float steer_cmd = std::clamp(yaw_err * 1.85f + 0.35f * ext_str, -1.4f, 1.4f);
        const float yaw_torque = (steer_cmd - cp.ang_vel[1]) * 310.0f;
        const Vec3 up_world = quat_rotate(q, Vec3{ 0.0f, 1.0f, 0.0f });
        const float roll_corr = -up_world.x * 480.0f - cp.ang_vel[2] * 65.0f;
        const float pitch_corr = up_world.z * 480.0f - cp.ang_vel[0] * 65.0f;
        backend_->apply_torque(cart.chassis, Vec3{ pitch_corr, yaw_torque, roll_corr });
    }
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

    for (size_t i = 0; i < citizens_.size(); ++i) {
        CitizenAgent& c = citizens_[i];
        c.schedule_role = active_role;
        const int desired_goal = (active_role == 0)
            ? c.dawn_node
            : ((active_role == 1) ? c.midday_node : c.home_node);

        if (c.current_target_node != desired_goal) {
            c.current_target_node = desired_goal;
            // Snap next hop from closest street node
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
        }

        const auto& hop = street_nodes_[static_cast<size_t>(std::clamp(c.next_hop_node, 0, kNumStreetNodes - 1))];
        const float goal_x = hop[0] + c.lane_offset * 0.75f;
        const float goal_z = hop[2] + ((static_cast<int>(i % 7) - 3) * 0.55f);

        float dx = goal_x - c.x;
        float dz = goal_z - c.z;
        const float dist = std::sqrt(dx * dx + dz * dz);

        if (dist < 2.2f) {
            if (c.next_hop_node != c.current_target_node) {
                c.next_hop_node = compute_next_graph_hop(c.next_hop_node, c.current_target_node);
            } else {
                // Local courtyard / market plaza milling circulation
                c.lane_offset = -c.lane_offset;
            }
        }

        float vx = 0.0f;
        float vz = 0.0f;
        if (dist > 0.25f) {
            const float spd = (dist < 2.5f && c.next_hop_node == c.current_target_node)
                ? (c.preferred_speed * 0.35f)
                : c.preferred_speed;
            vx = (dx / dist) * spd;
            vz = (dz / dist) * spd;
        }

        // Reciprocal avoidance away from approaching Jolt bullock carts (step aside toward covered roadside brick drains!)
        for (int ci = 0; ci < kNumCarts; ++ci) {
            const float cx = cart_tensor_[static_cast<size_t>(ci) * 13u + 0u];
            const float cz = cart_tensor_[static_cast<size_t>(ci) * 13u + 2u];
            const float rx = c.x - cx;
            const float rz = c.z - cz;
            const float d2 = rx * rx + rz * rz;
            if (d2 < 30.25f && d2 > 1e-4f) { // within 5.5 m radius
                const float d = std::sqrt(d2);
                const float repel = (5.5f - d) / 5.5f;
                vx += (rx / d) * repel * 2.4f;
                vz += (rz / d) * repel * 2.4f;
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
