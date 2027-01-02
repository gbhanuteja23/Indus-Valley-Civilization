#pragma once

#include "rt_sim/env.hpp"
#include "rt_sim/jolt_backend.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace rt {

// Headless C++20 Jolt Physics + Street-Graph Citizen Flow environment for Mature Harappan Mohenjo-daro.
// Strictly zero OpenGL/GLFW/ImGui dependencies; exposes contiguous float32 tensors for zero-copy nanobind PyTorch.
class IvcMohenjoDaroEnv final : public IEnvironment {
public:
    static constexpr int kNumCarts = 14;
    static constexpr int kNumWheels = kNumCarts * 2;
    static constexpr int kNumCitizens = 220;
    static constexpr int kNumStreetNodes = 44;

    // Compact RL / PyTorch policy observation:
    //   [0..1]     sin/cos solar time-of-day
    //   [2..45]    44 street-node crowd densities
    //   [46..129]  14 carts x 6 (x/200, y/10, z/200, sin_yaw, cos_yaw, forward_speed)
    static constexpr int kObsDim = 2 + kNumStreetNodes + kNumCarts * 6; // 130
    static constexpr int kActDim = kNumCarts * 2;                       // 28 (throttle, steer per cart; 0 = autopilot)

    explicit IvcMohenjoDaroEnv(const PhysicsRegimeConfig& config = PhysicsRegimeConfig::make_high_fidelity(false));
    ~IvcMohenjoDaroEnv() override = default;

    [[nodiscard]] EnvSpec spec() const override;
    void set_physics_regime(const PhysicsRegimeConfig& config) override;
    [[nodiscard]] const PhysicsRegimeConfig& physics_regime() const override { return config_; }

    void reset(uint64_t seed, std::span<float> obs_out) override;
    StepOutcome step(std::span<const float> action, std::span<float> obs_out) override;
    void set_command_flag(int flag_id, float value) override;
    void capture_snapshot(SceneSnapshot& out) const override;

    // Interactive solar clock [0..24) hours (advances automatically or scrubbed from Studio / Python)
    [[nodiscard]] float solar_hour() const noexcept { return solar_hour_; }
    void set_solar_hour(float hour) noexcept;
    void set_auto_advance_solar(bool enabled) noexcept { auto_solar_ = enabled; }
    [[nodiscard]] uint64_t step_count() const noexcept { return step_count_; }
    [[nodiscard]] int yielded_carts_count() const noexcept { return yielded_carts_count_; }
    [[nodiscard]] float min_cart_citizen_clearance_m() const noexcept { return min_cart_citizen_clearance_m_; }
    [[nodiscard]] float max_road_lateral_error_m() const noexcept { return max_road_lateral_error_m_; }

    // Optional interactive player avatar pose so carts & 220 citizens yield cleanly around the roaming player!
    void set_player_avatar_state(float x, float z, bool active) noexcept {
        player_avatar_x_ = x;
        player_avatar_z_ = z;
        player_avatar_active_ = active;
    }

    // Shared 2D pedestrian collision solver against ALL Lower-Town blocks, Citadel buildings, Great Bath walls/tank,
    // Citadel revetment walls/bastions (keeping Eastern Ramp traversable), lamp pedestals & roadside tree trunks!
    void resolve_pedestrian_collisions_2d(float& x, float& z, float radius) const noexcept;
    [[nodiscard]] bool is_point_blocked_2d(float x, float z, float pad) const noexcept;

    // Contiguous zero-copy float32 tensor buffers for nanobind PyTorch & Studio instanced sync:
    //   street_nodes_data : (kNumStreetNodes, 4) -> [x, z, citizen_density, cart_presence]
    //   cart_states_data  : (kNumCarts, 13)      -> [px, py, pz, qx, qy, qz, qw, vx, vy, vz, wx, wy, wz]
    //   wheel_poses_data  : (kNumWheels, 7)      -> [px, py, pz, qx, qy, qz, qw] (aligned to visual wheel +X hub)
    //   zebu_poses_data   : (kNumCarts, 7)       -> [px, py, pz, qx, qy, qz, qw]
    //   citizen_data      : (kNumCitizens, 6)    -> [px, py, pz, yaw_rad, speed_mps, schedule_role]
    [[nodiscard]] float* street_nodes_data() noexcept { return street_node_tensor_.data(); }
    [[nodiscard]] const float* street_nodes_data() const noexcept { return street_node_tensor_.data(); }
    [[nodiscard]] float* cart_states_data() noexcept { return cart_tensor_.data(); }
    [[nodiscard]] const float* cart_states_data() const noexcept { return cart_tensor_.data(); }
    [[nodiscard]] float* wheel_poses_data() noexcept { return wheel_tensor_.data(); }
    [[nodiscard]] const float* wheel_poses_data() const noexcept { return wheel_tensor_.data(); }
    [[nodiscard]] float* zebu_poses_data() noexcept { return zebu_tensor_.data(); }
    [[nodiscard]] const float* zebu_poses_data() const noexcept { return zebu_tensor_.data(); }
    [[nodiscard]] float* citizen_data() noexcept { return citizen_tensor_.data(); }
    [[nodiscard]] const float* citizen_data() const noexcept { return citizen_tensor_.data(); }

    [[nodiscard]] bool all_transforms_finite() const noexcept;

private:
    struct CartAgent {
        BodyHandle chassis = 0;
        BodyHandle wheel_left = 0;
        BodyHandle wheel_right = 0;
        int route_id = 0;
        size_t waypoint_idx = 0;
        float cruise_speed = 1.65f;
        bool yielded_to_crowd = false;
    };

    struct CitizenAgent {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float yaw = 0.0f;
        float speed = 1.2f;
        float preferred_speed = 1.25f;
        float lane_offset = 0.0f;
        int home_node = 0;
        int dawn_node = 0;
        int midday_node = 0;
        int current_target_node = 0;
        int next_hop_node = 0;
        int stroll_phase = 0;
        int schedule_role = 0; // 0 = Dawn Well/Bath, 1 = Midday Trade/Granary, 2 = Dusk Courtyard
    };

    void build_static_city_colliders();
    void spawn_wheeled_bullock_carts(uint64_t seed);
    void init_citizens(uint64_t seed);
    void step_carts(std::span<const float> action, float dt);
    void step_citizens(float dt);
    void sync_tensors_and_obs(std::span<float> obs_out);
    [[nodiscard]] float sample_ground_elevation(float x, float z) const noexcept;
    [[nodiscard]] int compute_next_graph_hop(int from_node, int goal_node) const noexcept;
    [[nodiscard]] static float signed_corridor_lateral_offset(float x, float z, float fwd_x, float fwd_z) noexcept;

    PhysicsRegimeConfig config_;
    std::unique_ptr<JoltPhysicsBackend> backend_;

    struct BuildingAABB2D {
        float x0 = 0.0f;
        float x1 = 0.0f;
        float z0 = 0.0f;
        float z1 = 0.0f;
        bool citadel_only = false;
    };

    std::vector<CartAgent> carts_;
    std::vector<CitizenAgent> citizens_;
    std::vector<std::array<float, 3>> street_nodes_;
    std::vector<std::array<float, 3>> tree_obstacles_; // [x, z, radius] indigenous roadside tree/curb obstacles
    std::vector<BuildingAABB2D> building_aabbs_;       // Solid architectural AABBs for NPC & Playable Avatar collision
    std::vector<std::vector<std::array<float, 3>>> cart_routes_;

    std::vector<float> street_node_tensor_;
    std::vector<float> cart_tensor_;
    std::vector<float> wheel_tensor_;
    std::vector<float> zebu_tensor_;
    std::vector<float> citizen_tensor_;

    uint64_t step_count_ = 0;
    double sim_time_sec_ = 0.0;
    float solar_hour_ = 8.75f; // Start in crisp morning Harappan activity
    bool auto_solar_ = true;
    int yielded_carts_count_ = 0;
    float min_cart_citizen_clearance_m_ = 99.0f;
    float max_road_lateral_error_m_ = 0.0f;
    float player_avatar_x_ = 0.0f;
    float player_avatar_z_ = 0.0f;
    bool player_avatar_active_ = false;
};

} // namespace rt
