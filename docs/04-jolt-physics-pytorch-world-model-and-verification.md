# 04 — Jolt Wheeled Bullock-Cart Physics, `nanobind` PyTorch Policy & v1.0 Verification

[← 03 Blender MCP Asset Pipeline](03-blender-mcp-harappan-asset-pipeline.md) · [Back to Main README](../README.md)

This guide details the headless C++20 **Jolt Physics v5.2.0** simulation (`rt::IvcMohenjoDaroEnv`), the zero-copy `nanobind` ↔ **PyTorch** crowd-logistics policy & world model (`ivc_world_model.py`), C++ **ONNX Runtime** deployment, and the Verification Gate `1`–`4` benchmarks.

---

## 1. Jolt Wheeled Bullock-Cart Dynamics (`IvcMohenjoDaroEnv`)

![Wheeled Zebu Bullock Carts, Covered Roadside Drains & Walking Citizens](../images/RealityTransformer-Renders/Image3.png)

Defined in [`cpp/rt_sim_core/include/rt_sim/ivc_mohenjo_daro_env.hpp`](../cpp/rt_sim_core/include/rt_sim/ivc_mohenjo_daro_env.hpp) and [`cpp/rt_sim_core/src/ivc_mohenjo_daro_env.cpp`](../cpp/rt_sim_core/src/ivc_mohenjo_daro_env.cpp), `IvcMohenjoDaroEnv` runs at `60 Hz` with **zero OpenGL/GLFW/ImGui dependencies** so it executes identically inside headless multi-threaded Python training (`VecEnvRunner` / `IvcMohenjoDaroSim`) and interactive `RealityTransformer Studio` (`--scene ivc_live`):

1. **Articulated Rigid-Body Cart Assembly (`14` Carts = `42` Dynamic Jolt Bodies + `28` Hinge Constraints):**
   - **Chassis (`BoxShape`):** `1.08 × 0.28 × 2.24 m`, mass `120 kg`, lowered `-0.10 m` center-of-mass offset for roll stability.
   - **Left & Right Solid Wooden Wheels (`2 × CylinderShape`):** Radius `0.52 m`, thickness `0.096 m`, mass `20 kg` each, friction `0.90`, attached to the chassis axle (`±0.76 m` half-track) via `JoltPhysicsBackend::add_hinge_joint` (`JPH::HingeConstraint`).
   - **Traction, Anisotropic Lateral Grip & Draft-Pole Stabilization:** Each physics step applies forward draft-team traction force, wheel-axle drive torque (`backend_->apply_torque`), lateral wheel slip damping (`-lat_speed * 560 N·s/m`), right-hand Harappan lane passing offsets (`+1.45 m` from avenue centerline so opposing carts pass cleanly on `9.0 m` avenues), inter-cart headway braking (`< 8.5 m`), and draft-yoke pitch/roll stabilization.
   - **Exact Wheel Spin Quaternion Synchronization:** Jolt spins each wheel cylinder around its local `+Y` axis; `sync_tensors_and_obs()` composes `q_vis = q_jolt * rot_z(+90°)` so the visual 3-plank wooden *ekka* wheel (`+X` hub in `bullock_cart_wheel.usda`) exhibits true rolling angular velocity matched to linear ground travel!

---

## 2. 220-Citizen Street-Graph Flow & Harappan Daily Solar Schedule

`220` Harappan citizens navigate a `44`-node street and Citadel-ramp graph (`40` Lower-Town avenue/lane intersections + `4` Citadel Ceremonial Ramp / Gate / Great Bath / Granary nodes), conditioned continuously on the `27.32°N` solar clock:

| Solar Window | Active Schedule Role | Urban Destinations & Behavior |
| :--- | :--- | :--- |
| **Dawn (`05:00 – 08:30`)** | `Role 0: Wells & Great Bath` | Citizens draw water at public brick wells along the avenues and ascend the Eastern Ceremonial Ramp to gather around the **Great Bath Precinct** (`Image3.png`, `Image4.png`). |
| **Midday (`08:30 – 16:30`)** | `Role 1: Trade & Workshops` | Active commerce at Central Avenue crossroads bazaars, Eastern Pottery Kiln Quarter, and Citadel Granary loading forecourts (`Image1.png`). |
| **Dusk (`16:30 – 05:00`)** | `Role 2: Courtyard Return` | Bullock carts throttle down (`0.25×` park speed); citizens route home to their assigned domestic courtyard insulae. |

* **Reciprocal Bullock-Cart Avoidance:** Whenever an approaching bullock cart enters within `5.5 m` of a pedestrian, a smooth radial repulsion vector steers the citizen aside toward the covered roadside brick drain curb while the PyTorch logistics policy simultaneously modulates cart throttle and steering.

---

## 3. Zero-Copy `nanobind` ↔ PyTorch Policy & C++ ONNX Runtime

```mermaid
sequenceDiagram
    participant Cpp as C++20 IvcMohenjoDaroEnv (Jolt v5.2.0)
    participant NB as nanobind _rt_core (Zero-Copy Views)
    participant PT as PyTorch ivc_world_model.py
    participant ONNX as assets/ivc/models/ivc_logistics_policy.onnx
    participant Studio as RealityTransformer Studio (rt::OnnxPolicyRunner)

    Cpp->>NB: Contiguous float32 std::vector buffers
    NB->>PT: torch.from_numpy() (identical data_ptr, 0 copies)
    PT->>Cpp: Dawn / Midday / Dusk rollouts (2,100 transitions)
    PT->>PT: Train HarappanLogisticsPolicyNet [B,130]->[B,28]\n& HarappanCrowdDynamicsModel
    PT->>ONNX: Export opset-17 ONNX ("state" -> "action")
    ONNX->>Studio: Loaded on CPU Execution Provider (0 MB GPU VRAM)
    Studio->>Cpp: 60 Hz closed-loop policy.act(obs) -> env.step(act)
```

### Zero-Copy Tensor Layout ([`cpp/rt_py/bindings.cpp`](../cpp/rt_py/bindings.cpp))
`_rt_core.IvcMohenjoDaroSim` exposes six C-contiguous `float32` views directly from C++ memory (`nb::rv_policy::reference_internal`), verified in [`scripts/ivc_sim/ivc_world_model.py`](../scripts/ivc_sim/ivc_world_model.py) via `assert tensor.data_ptr() == ndarray.__array_interface__["data"][0]`:
* `obs_view()` → **`(130,)`**: `[sin(solar), cos(solar)]` (`2`) + `44` street-node crowd densities + `14` carts × `(x/200, y/10, z/200, sin_yaw, cos_yaw, speed/2)` (`84`).
* `street_nodes_view()` → **`(44, 4)`**: `[node_x, node_z, citizen_gaussian_density, cart_gaussian_presence]`.
* `cart_states_view()` → **`(14, 13)`**: `[px, py, pz, qx, qy, qz, qw, vx, vy, vz, wx, wy, wz]`.
* `wheel_poses_view()` → **`(28, 7)`**: `[px, py, pz, qx, qy, qz, qw]`.
* `zebu_poses_view()` → **`(14, 7)`**: `[px, py, pz, qx, qy, qz, qw]`.
* `citizen_states_view()` → **`(220, 6)`**: `[px, py, pz, yaw_rad, speed_mps, schedule_role]`.

### Live Python UDP `StateBridge` Streaming (`127.0.0.1:5555`)
In addition to running the compiled C++ ONNX policy natively inside Studio, `RealityTransformer Studio` listens automatically on **UDP `127.0.0.1:5555`** (`StageManager::PollStateBridge`). Running:
```bash
./scripts/run_ivc.sh stream-bridge --stream-seconds 60
```
streams all `276` `/World/DynamicAgents/{Cart_*, Wheel_*, Zebu_*, Citizen_*}` poses live from external Python/PyTorch into the OpenUSD stage at `60 Hz` (`~18.8 KB` per binary `"RTSB"` UDP datagram), switching the Stage Inspector badge automatically to `Driven by Python State Bridge`.

---

## 4. v1.0 Verification Gate Results

### Gate 1 & CTest Unit + OpenGL 4.6 Runtime Suite
* `10/10` (`100%`) C++20 unit & OpenGL 4.6 runtime test suites passed (`rt_sim_determinism`, `rt_sim_regimes`, `rt_sim_hal_tejas`, `RT_UsdCoreTests`, `M1_UnitTests`, `M1_RHIRuntimeTests`, `M2_SceneTests`, `M2_SceneGLTests`, `M3_PathTracerTests`, `M3_PathTracerGLTests`).
* Synthetic 500-instance `PointInstancer` + shallow-water benchmark ([`tools/verify_gate1_instancing.py`](../tools/verify_gate1_instancing.py)) loaded in **`18.8 ms`** (`4` unique GPU meshes, `501` static colliders) and rendered cleanly in both `RasterPBR` and `PathTraced`.

### Gate 2 — Parametric Harappan `.usda` Kit Audit
* [`tools/blender_ivc/verify_kits.py`](../tools/blender_ivc/verify_kits.py): **`16/16` `.usda` kits** and **`21` PBR texture maps** passed all triangle-budget, `(1, 1, 1)` transform, and `primvars:st` UV checks.

### Gate 3 — Full Mohenjo-daro City Load, VRAM & OpenGL 4.6 FPS (`NVIDIA GeForce RTX 5060 Laptop GPU`)
Measured via [`tools/verify_gates_v1.py`](../tools/verify_gates_v1.py):
* **OpenGL 4.6 Adapter:** `D3D12 (NVIDIA GeForce RTX 5060 Laptop GPU)`
* **Stage Load Time (`scenes/mohenjo_daro_v1.usda`):** **`2,400.88 ms` (`2.40 s` < `3.0 s` gate)** (`310` authored prims, `57` unique GPU meshes, `4,280` instanced entities, `495` static colliders, `529,974` triangles).
* **Steady-State `RasterPBR` + Live Jolt + ONNX Policy Throughput:** **`352.0 FPS`** sustained across `1,800` unthrottled frames (`1280×720`); VSync-locked `~58–60 FPS` in interactive Studio (`Image1.png`–`Image5.png`).
* **Total GPU VRAM (`nvidia-smi`):** **`1,805 MB / 8,151 MB` (`1.76 GB` < `4.0 GB` gate)**.

### Gate 4 — PyTorch Policy Training & 10-Minute (`36,000`-Step) Continuous Jolt Soak
Measured via [`scripts/ivc_sim/ivc_world_model.py`](../scripts/ivc_sim/ivc_world_model.py):
* **Training Convergence (`2,100` Dawn/Midday/Dusk transitions):** `policy_mse = 0.01387`, `dynamics_mse = 0.000016`, exported [`assets/ivc/models/ivc_logistics_policy.onnx`](../assets/ivc/models/ivc_logistics_policy.onnx) (`150,118` bytes, opset 17).
* **10.0-Simulated-Minute (`36,000` Steps @ 60 Hz) Continuous Jolt Soak:**
  - Throughput: **`1,034.1 steps/sec`** (`34.81 s` wall time for `36,000` Jolt + PyTorch policy steps)
  - Finiteness: **`all_transforms_finite = true`** (`0` NaNs / `0` constraint explosions)
  - Max Cart Cruise Speed: **`1.90 m/s`**
  - Max Jolt Wheel-Hinge Axle Drift across `36,000` steps: **`0.0002 m` (`0.2 mm`)**
  - Daily Schedule Transitions Observed: **`[0, 1, 2]`** (Dawn Wells/Bath → Midday Trade → Dusk Home)

---

## 5. `v1.1` Physics Safety, Dual ONNX World Model Studio & Playable Avatar

### 5.1 Traffic, Road-Edge Curb & Crowd Separation Fixes (`IvcMohenjoDaroEnv`)
* **Zero Off-Road Bullock Carts (`max_road_lateral_error_m = 2.97 m`):** Converted cart loops to orthogonal 6-waypoint routes strictly following `9.0 m` paved avenues, added single-axle in-place bullock-cart turnarounds, registered continuous `±4.35 m` brick-drain curb & roadside Pipal/Neem tree-trunk Jolt colliders, and fixed the coordinate-free `edge_restore_steer` boundary guard.
* **Zero Cart-Through-Citizen Collisions (`min_cart_citizen_clearance_m = 2.885 m`):** Evaluates a full forward safety capsule spanning `[chassis + draft pole + Zebu team]` (`[-2.5 m, +5.5 m]` longitudinal, `±2.1 m` lateral) that cleanly brakes carts to `0 m/s` whenever any citizen or the playable avatar crosses ahead.
* **Zero Ramp Crowding / Flickering (`min_pairwise_citizen_dist_m = 0.812 m`):** Extended `EasternCitadelRamp` flush to the Western Blvd floor (`X = -23.6 m`), assigned bidirectional ascending/descending pedestrian lanes on the ramp, distributed waiting citizens around 8-point plaza stroll rings, and added a 2-pass `O(N)` spatial-hash pairwise separation solver (`minDist = 0.84 m`).

### 5.2 Live `World Model Studio` Panel (`Play/Pause [P]`, `Step +1 [N]`, Dual ONNX)
* [`scripts/ivc_sim/ivc_world_model.py`](../scripts/ivc_sim/ivc_world_model.py) trains and exports **both** opset-17 ONNX models:
  - [`assets/ivc/models/ivc_logistics_policy.onnx`](../assets/ivc/models/ivc_logistics_policy.onnx) (`policy_mse = 0.003297`)
  - [`assets/ivc/models/ivc_crowd_dynamics_wm.onnx`](../assets/ivc/models/ivc_crowd_dynamics_wm.onnx) (3-head ensemble `dynamics_mse = 2.2e-5` matching `rt::OnnxWorldModelRunner`)
* `WorldModelPanel` (`cpp/rt_renderer/src/ui/WorldModelPanel.{h,cpp}`) now binds directly to `ivc_live`, exposing **`Play/Pause (P)`**, **`Step +1 (N)`**, **`Reset`**, `WM Rollout Horizon` slider, CPU ONNX inference latencies, state L2 drift, epistemic uncertainty (`std`), and live cart/crowd safety telemetry.

### 5.3 Interactive 1st/3rd-Person Playable Harappan Avatar (Hotkey `[5]` / `[V]`)
* Authored `/World/DynamicAgents/PlayerAvatar_0..2` (`Priest-King Elder`, `Harappan Merchant`, `Indus Artisan`) in [`scenes/mohenjo_daro_v1.usda`](../scenes/mohenjo_daro_v1.usda).
* Pressing **`[5]`** (or launching with `--preset 5`) enters Playable Harappan Avatar Mode (`[V]` toggles **3rd-Person Spring-Arm Orbit ↔ 1st-Person Eye**):
  - Camera-relative `WASD` walk (`3.1 m/s`) + `Left Shift` jog (`5.8 m/s`), `RMB` drag / `Q`/`E` yaw-pitch orbit, mouse-wheel zoom (`2.2–7.5 m`), procedural stride bob/sway, and Fast-Travel buttons (`First St`, `Citadel Ramp`, `Great Bath`).
  - Full 2D circle-vs-building-AABB, Citadel revetment wall (with open Eastern Ceremonial Ramp passage `Z ∈ [-4.4..+4.4]`), Great Bath parapet/rim, roadside tree trunk, and bullock-cart collision response.
  - Feeds live player position into `IvcMohenjoDaroEnv::set_player_avatar_state(x, z, true)` every physics step so oncoming Jolt bullock carts brake and Harappan citizens smoothly yield around you:

![Playable Harappan Avatar Third-Person Exploration in Mohenjo-daro](../images/v1.1/playable_avatar_3p_v11.png)

### 5.4 `v1.1` Verification Scorecard
* **10-Minute (`36,000`-Step @ 60 Hz) Soak:** `1,007.5 steps/s` · `0` NaNs · `0.0002 m` max wheel-hinge drift · `2.97 m` max road lateral offset · `2.885 m` min cart-citizen clearance · `0.812 m` min pairwise citizen distance.
* **C++20 + OpenGL 4.6 CTest Suite:** **`10/10` suites PASS** (`11.96 s`).
* **Upstream Isolation Audit:** `git -C /mnt/d/1-Projects/0-RealityTransformer status --porcelain` → **empty (`0` modifications)**.

---

## 6. Future Roadmap (`v1.2+`)

* **Cascaded Directional Sun Shadow Maps in `RasterPBR`:** Add real-time 3-cascade CSM shadows from the `27.32°N` sun in `RasterPreviewPass` to complement SSAO and the compute path tracer's exact ray-traced shadows.
* **Skeletal Citizen & Zebu Walk Cycles:** Upgrade procedural walking bob/sway to GPU vertex-skinned instanced walk, water-drawing, and potter's-wheel animations.
* **Indus Dockyard & Riverine Meluhha Trade Boats:** Extend the eastern Indus river channel with flat-bottomed wooden reed/plank cargo boats, dockside ramp unloading, and interactive steatite seal cargo stamping.
* **Interactive Drain Hydraulics & Monsoon Rainfall Mode:** Dynamic water level & flow-velocity visualization inside the covered roadside brick drains, sedimentation soak-pits, and Great Bath corbelled culvert outfall.
