# Indus Valley Civilization (Mature Harappan c. 2500 BCE) — Mohenjo-daro Simulation v1.1

![The Great Bath v1.1 — Progressive GLSL 460 Compute Path Tracing with Beer-Lambert Depth Absorption, Submerged Steps, Beveled Harappan Piers & Madder Gallery Drapes](images/v1.1/great_bath_pathtraced_v11.png)

> **Interactive Real-Time OpenGL 4.6 Hardware-Instanced PBR + Progressive GLSL 460 Compute Path-Traced Urban, Hydraulic, Physics & Neural Crowd-Logistics Simulation of Mature Harappan Mohenjo-daro (c. 2600–1900 BCE).**
>
> Built on a standalone C++20 fork of **RealityTransformer** (`OpenGL 4.6` · `GLSL 460` · `Jolt Physics v5.2.0` · `OpenUSD #usda 1.0` · `nanobind` Zero-Copy `PyTorch` → `ONNX Runtime`) paired with a parametric **Blender 5.3.1 MCP** procedural asset pipeline.

---

## Live Studio Gallery (`RealityTransformer Studio v1.1`)

| **Great Bath `RasterPBR` (Live Beer-Lambert + Caustics + SSAO)** | **Playable 1st/3rd-Person Harappan Avatar (Hotkey `[5]` / `[V]`)** |
| :---: | :---: |
| ![Great Bath v1.1 Live RasterPBR with Translucent Turquoise Water, Caustics, Wet Rim Bricks & Draped Citizens](images/v1.1/great_bath_raster_v11.png) | ![Playable Harappan Avatar Third-Person Exploration on First Street with Reciprocal Bullock-Cart Braking & Citizens](images/v1.1/playable_avatar_3p_v11.png) |
| *Real-time `RasterPBR` (`0` WSLg D3D12 GL errors via `glBlitNamedFramebuffer`): translucent Beer-Lambert water over submerged steps, dual-scroll solar caustics, capillary waterline brick wetness, SSAO contact shadows, beveled piers, madder cloth drapes, and smooth lofted Harappan citizens.* | *Hotkey `[5]` interactive exploration (`WASD` + `Shift` jog, `[V]` 1st/3rd-person toggle, 3 selectable Harappan archetypes): spring-arm camera, city/ramp/tree collision, and live reciprocal Jolt cart braking & citizen yielding.* |

| **24h `27.32°N` Lunar Night (`19.98 h`) & Terracotta Oil Lamps** | **Bipartite Citadel, Lower Town & Instanced Pipal/Neem Trees** |
| :---: | :---: |
| ![Mohenjo-daro at 19.98 h under Full Moon, 3D Starfield & Warm 2200K Terracotta Oil Lamps](images/v1.1/night_1998h_lunar_lamps.png) | ![Western Citadel, Eastern Ramp, Orthogonal Streets & UsdGeomPointInstancer Indigenous Harappan Trees](images/v1.1/citadel_lowertown_trees_v11.png) |
| *Full `0.00–23.99 h` celestial ephemeris: opposite-phase Full Moon with Maria detail, 3D starfield, silver lunar water reflections, and 8 dusk-activated `~2200 K` terracotta oil-lamp / gateway brazier pools alongside the live `World Model Studio` panel.* | *Low-poly indigenous Pipal (`Ficus religiosa`) & Neem (`Azadirachta indica`) trees with instanced foliage clusters (`972` `UsdGeomPointInstancer` placements) lining avenues, public wells, and courtyards with Jolt road-edge trunk colliders.* |

| **Hotkey `[4]` Carved Steatite Pashupati Seal Inspector (PT)** | **Dawn Bullock-Cart Logistics & Covered Brick Drains** |
| :---: | :---: |
| ![Path-Traced Grazing-Light Inspection of 3.2cm Carved Steatite Pashupati Seal](images/RealityTransformer-Renders/Image7.png) | ![Wheeled Zebu Bullock Carts, Covered Drains & Citizens Approaching Citadel Ramp](images/RealityTransformer-Renders/Image3.png) |
| *Close-up GLSL 460 compute path-traced inspection (`14.35 h` grazing sunlight) of the `3.2 cm × 3.2 cm × 0.8 cm` carved steatite Pashupati Seal (`2,172` tris + `1024×1024` normal/albedo maps baked from `Shiva_Pashupati.jpg`).* | *Jolt hinge-wheeled zebu bullock carts hauling grain & terracotta jars along `9.0 m` avenues flanked by covered roadside brick drains (with removable gypsum inspection slabs), continuous curb colliders, and pedestrian safety-capsule braking.* |

---

## What's New in `v1.1` (Tracks A → B → C)

* **Track A — Engine Stability, Traffic Safety, Lunar Night & `World Model Studio` (`76a3b10`):**
  * Replaced `glCopyImageSubData` with core OpenGL 4.6 DSA `glBlitNamedFramebuffer`, eliminating all `GL_INVALID_OPERATION` spam on Windows WSLg D3D12 while restoring live translucent Great Bath refraction.
  * Fixed bullock-cart off-road excursions (`max_road_lateral_error_m = 2.97 m`), added full `0 m/s` `[chassis + draft pole + Zebu]` pedestrian safety-capsule braking (`min_cart_citizen_clearance_m = 2.885 m`), and eliminated Citadel Ramp crowd flickering via flush ramp geometry, bidirectional lanes, and 2-pass `O(N)` spatial-hash separation (`min_pairwise_citizen_dist_m = 0.812 m`).
  * Added full `0.00–23.99 h` `27.32°N` Solar + Lunar ephemeris (Full Moon disk, starfield, lunar water speculars) + 8 dusk-activated `~2200 K` Harappan oil-lamp/brazier point lights.
  * Wired both `ivc_logistics_policy.onnx` and 3-head `ivc_crowd_dynamics_wm.onnx` into the top-left **`World Model Studio`** panel with **`Play/Pause (P)`**, **`Step +1 (N)`**, **`Reset`**, `WM Rollout Horizon` slider, and live ONNX latency/drift telemetry.
* **Track B — Visual Realism, Great Bath Overhaul, SSAO & Instanced Flora (`f7e1a01`):**
  * Upgraded `hero_great_bath.usda` (`16,216` tris) with beveled piers (`2.2 cm`), stepped sandstone plinths & capitals, dark teak corbel bolsters, bleached sandstone deck tiles contrasting against damp inner tank brick, pleated madder cloth gallery drapes, benches, and amphorae.
  * Upgraded `water_great_bath.frag`, `pbr_preview.frag`, and `pathtrace.comp` with true Beer-Lambert depth absorption (`exp(-vec3(0.55, 0.16, 0.12) * d)`), dual-scroll underwater solar caustics, World-Y capillary waterline brick wetness (`38%` darker albedo, `0.22` roughness), fast 8-tap **SSAO** contact shadows, and fixed water-plane `frontFace` orientation for artifact-free translucent path tracing (`maxBounces = 7`, `enableDenoiser = true` on Preset `[3]`).
  * Generated low-poly Harappan Pipal & Neem trees + instanced leaf clusters (`tree_pipal_harappan.usda`, `tree_neem_harappan.usda`, `tree_leaf_cluster_harappan.usda`) via `UsdGeomPointInstancer` (`972` urban placements), 3 smooth lofted Harappan citizen archetypes (`Priest-King Elder`, `Merchant`, `Artisan`), and seamless 3D-lofted Zebu bullocks.
* **Track C — Interactive 1st/3rd-Person Playable Harappan Avatar (`8ea3df7`):**
  * Added **Hotkey `[5]` (`--preset 5`)** Playable Harappan Avatar exploration with **`[V]`** 3rd-Person Orbit ↔ 1st-Person Eye toggle, archetype selector, fast-travel buttons (`First St`, `Citadel Ramp`, `Great Bath`), camera-relative `WASD` walk / `Left Shift` jog, spring-arm collision camera, and live `set_player_avatar_state()` so Jolt bullock carts brake and citizens yield around the player.

---

## v1.1 Benchmark & Verification Scorecard

| Metric | Target Gate | v1.1 Measured Result |
| :--- | :--- | :--- |
| **OpenUSD City Stage (`mohenjo_daro_v1.usda`)** | `< 3.0 s` load / `< 4.0 GB` VRAM | **`22/22` kits**, **`972` `UsdGeomPointInstancer` placements** (buildings + infra + trees + leaf clusters), `279` dynamic agents (`+3` playable avatars) |
| **WSLg D3D12 OpenGL 4.6 (`NVIDIA RTX 5060`)** | `0` GL errors / `> 60 FPS` | **`0` `GL_INVALID_OPERATION` errors** (`glBlitNamedFramebuffer` + 8-tap SSAO + Beer-Lambert water/caustics); smooth VSync-locked `~60 FPS` Studio |
| **Blender 5.3.1 MCP Asset Kit Audit (`verify_kits.py`)** | `< 35k` Great Bath / `< 3k` house | Great Bath: **`16,216` tris** · Trees: **`382–620` tris** (`80`-tri instanced leaves) · Smooth Citizens: **`620–800` tris** · Zebu: **`1,444` tris** (`22/22` PASS) |
| **10-Minute (`36,000`-Step @ 60 Hz) Jolt + PyTorch Soak** | `0` NaNs / `0` collisions / `0` off-road | **`1,007.5 steps/s`** · **`0.2 mm`** max wheel-hinge drift · **`2.97 m`** max road offset (`0` off-road) · **`2.885 m`** min cart-citizen clearance · **`0.812 m`** min citizen spacing |
| **ONNX Policy & 3-Head World Model Convergence** | Converged MSE + C++ CPU inference | `policy_mse = 0.003297` · `dynamics_mse = 2.2e-5` · both `ivc_logistics_policy.onnx` & `ivc_crowd_dynamics_wm.onnx` live in `World Model Studio` |
| **C++20 Unit & OpenGL 4.6 Runtime CTest Suite** | `100%` passing | **`10/10` suites PASS** (`rt_sim_*`, `RT_UsdCoreTests`, `M1_*`, `M2_*`, `M3_*`) in `11.96 s` |

---

## Quick Start (Windows PowerShell & WSL2 Linux)

### Launch Interactive Studio
From **Windows PowerShell** (via WSLg hardware-accelerated NVIDIA OpenGL 4.6):
```powershell
.\run_ivc.ps1 studio
```
Or directly inside **WSL2 Ubuntu**:
```bash
./scripts/run_ivc.sh studio
```

### Interactive Studio Controls & Hotkeys
* **`1`** — **Citadel & Lower Town Free-Fly (`RasterPBR`):** `RMB + WASD/QE` (+ `Left Shift` boost) aerial navigation across the bipartite mound, avenues, and instanced Harappan trees.
* **`2`** — **First Street Citizen Walk (`RasterPBR`):** Ground-clamped eye-level (`1.72 m`) spectator walk along covered roadside brick drains and passing zebu bullock carts.
* **`3`** — **Great Bath Compute Path-Traced Photomode (`PathTraced`):** Locks camera and pauses dynamic agents for progressive 7-bounce GLSL 460 path tracing + A-Trous denoising over the translucent turquoise tank (`10.65 h`).
* **`4`** — **Pashupati Steatite Seal Inspector (`PathTraced`):** Macro grazing-sunlight (`14.35 h`) path-traced relic view of the `3.2 cm × 3.2 cm × 0.8 cm` carved steatite seal.
* **`5`** — **Playable Harappan Avatar Mode (`RasterPBR`):** Spawn as a **Priest-King Elder**, **Harappan Merchant**, or **Indus Artisan** (`WASD` walk, `Left Shift` jog, `RMB` / `Q`/`E` orbit, scroll zoom, **`[V]`** toggle **3rd-Person Orbit ↔ 1st-Person Eye**). Carts brake and citizens yield as you roam Mohenjo-daro.
* **`P` / `N`** — **World Model Studio Playback:** Pause/Resume (`P`) and Single-Frame Step (`N`) the live Jolt Physics + ONNX Policy & Dynamics World Model directly from the docked **`World Model Studio`** panel.
* **Docked Panel (`Mohenjo-daro Simulation & Solar Ephemeris (27.3N)`):** Scrub **Solar Hour (`0.00 – 23.99 h`)** through day, golden-hour dusk, and full-moon lantern-lit night, toggle **Auto-Advance Daily Cycle**, switch Avatar archetypes, or fast-travel (`First St`, `Citadel Ramp`, `Great Bath`).

### Additional CLI Workflows
```bash
# Regenerate procedural bipartite Mohenjo-daro OpenUSD stage, trees & navigation graph
./scripts/run_ivc.sh rebuild-city

# Train zero-copy nanobind PyTorch policy + 3-head world model, export ONNX & run 10-min Jolt soak
./scripts/run_ivc.sh train-policy

# Stream external Python/PyTorch world-model poses live into Studio over UDP (127.0.0.1:5555)
./scripts/run_ivc.sh stream-bridge --stream-seconds 60

# Render camera/photomode presets headlessly at 1600x900
./scripts/run_ivc.sh render-presets
```

### Build from Source (Standalone CMake + Ninja)
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DRT_BUILD_SIM_CORE=ON -DRT_BUILD_USD=ON \
  -DRT_BUILD_INFERENCE=ON -DRT_BUILD_RENDERER=ON \
  -DRT_BUILD_PYTHON=ON -DRT_BUILD_TESTS=ON \
  -DPython_EXECUTABLE="$(pwd)/.venv/bin/python"

cmake --build build -j8
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1280x720x24" \
  ctest --test-dir build -R "^(rt_sim_|RT_UsdCoreTests|M1_|M2_|M3_)" --output-on-failure
```

---

## Complete Documentation Index (`docs/`)

The full engineering blueprint, `v1.0 → v1.1` development process, shader/USD internals, Blender MCP procedural modeling pipeline, and physics/world-model verification are documented across four focused guides:

1. [**01 — Development Process, Engineering Plan & Historical Guardrails**](docs/01-development-process-and-plan.md)
   *Chronological `v1.0` & `v1.1` build narrative (Tracks A–C), upstream isolation architecture, WSL2 ↔ Windows Blender 5.3.1 MCP bridge, archaeological constraints, and key engineering problems solved.*
2. [**02 — C++20 Engine, Instanced OpenUSD Loader & GLSL 460 Shaders**](docs/02-engine-rendering-and-usd-architecture.md)
   *`rt_usd`, `StageManager`, hardware-instanced `RasterPBR`, `glBlitNamedFramebuffer` water refraction + Beer-Lambert caustics + waterline wetness, 8-tap SSAO, 32-texture GLSL 460 SAH-BVH path tracer, `27.32°N` 24h Solar/Lunar ephemeris & terracotta oil lamps.*
3. [**03 — Parametric Blender 5.3.1 MCP Asset Kit & Bipartite City Assembly**](docs/03-blender-mcp-harappan-asset-pipeline.md)
   *Deep-dive into `tools/blender_ivc/*.py`, beveled Great Bath architecture & madder drapes, `UsdGeomPointInstancer` Pipal/Neem trees & leaf clusters, smooth lofted Harappan citizens & Zebu, `Shiva_Pashupati.jpg` relief baking, and `22/22` kit audit.*
4. [**04 — Jolt Wheeled Bullock-Cart Physics, `nanobind` PyTorch World Model & Playable Avatar**](docs/04-jolt-physics-pytorch-world-model-and-verification.md)
   *`IvcMohenjoDaroEnv`, Jolt hinge-wheeled cart curb/pedestrian safety, `O(N)` spatial-hash crowd separation, zero-copy `nanobind` PyTorch → dual ONNX (`policy` + 3-head `dynamics_wm`), `World Model Studio` `[P]`/`[N]` controls, Playable Avatar `[5]`/`[V]`, and `v1.1` verification gates.*

---

## Repository Layout

```text
0-Indus-Valley-Civilization/
├── CMakeLists.txt                  # Root C++20 CMake build (offline FetchContent fallback support)
├── run_ivc.ps1                     # Windows PowerShell launcher into WSLg NVIDIA OpenGL 4.6 Studio
├── scripts/
│   ├── run_ivc.sh                  # Unified CLI (studio | train-policy | stream-bridge | rebuild-city | render-presets)
│   └── ivc_sim/
│       ├── build_city_usda.py      # Procedural bipartite Citadel + Lower Town + instanced trees + playable avatars
│       └── ivc_world_model.py      # Zero-copy nanobind PyTorch policy & 3-head WM trainer, ONNX export & 10-min soak
├── cpp/
│   ├── rt_sim_core/                # Headless C++20 Jolt Physics v5.2.0 backend & IvcMohenjoDaroEnv
│   ├── rt_usd/                     # Zero-dependency ASCII OpenUSD (#usda 1.0) parser, PointInstancer & UDP StateBridge
│   ├── rt_inference/               # CPU ONNX Runtime C++20 OnnxPolicyRunner & OnnxWorldModelRunner (0 MB GPU VRAM)
│   ├── rt_py/                      # nanobind zero-copy Python 3.11 extension (_rt_core)
│   └── rt_renderer/                # OpenGL 4.6 Instanced PBR, SSAO, Beer-Lambert Water, GLSL 460 PT, 24h Ephemeris & Studio
├── shaders -> cpp/rt_renderer/shaders
├── tools/
│   ├── blender_ivc/                # Deterministic bpy generators executed over Windows Blender 5.3.1 MCP
│   ├── verify_gate1_instancing.py  # Gate 1 500-instance hardware batching & shallow-water verifier
│   └── verify_gates_v1.py          # Gate 3 & Gate 4 NVIDIA RTX FPS/VRAM benchmark & headless renderer
├── assets/ivc/
│   ├── kits_usda/                  # 22 canonical Y-up Harappan .usda architecture, tree, vehicle, citizen & seal kits
│   ├── textures/                   # 19 seamless 1024x1024 PBR maps (strict sRGB Base Color, Non-Color Normal/Roughness)
│   ├── models/                     # Trained opset-17 ivc_logistics_policy.onnx & ivc_crowd_dynamics_wm.onnx
│   └── refs/                       # Archaeological reference photographs & Mature Harappan map
├── scenes/
│   ├── mohenjo_daro_v1.usda        # Full bipartite Mohenjo-daro stage (972 PointInstancer items, 279 dynamic agents)
│   └── mohenjo_daro_navgraph.json  # Street graph, bullock-cart routes, static block/tree colliders & camera presets
├── images/
│   ├── v1.1/                       # v1.1 RTX 5060 renders (Great Bath PT/PBR, Lunar Night, Trees, Playable Avatar)
│   ├── RealityTransformer-Renders/ # v1.0 Windows WSLg Studio captures (Image1.png .. Image7.png)
│   └── *.jpg / *.png               # Historical & archaeological reference imagery
└── docs/                           # Modular technical & historical documentation (01..04)
```

---

## License

Licensed under the [Apache License 2.0](LICENSE).
