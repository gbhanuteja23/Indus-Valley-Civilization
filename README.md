# Indus Valley Civilization (Mature Harappan c. 2500 BCE) — Mohenjo-daro Simulation v1.2

![The Great Bath v1.2 — Progressive GLSL 460 Compute Path Tracing with Hanging Terracotta Lamps, Beer-Lambert Depth Absorption, Submerged Steps & Madder Gallery Drapes](images/v1.2/great_bath_pathtraced_v12.png)

> **Interactive Real-Time OpenGL 4.6 Hardware-Instanced PBR + Progressive GLSL 460 Compute Path-Traced Urban, Hydraulic, Physics & Neural Crowd-Logistics Simulation of Mature Harappan Mohenjo-daro (c. 2600–1900 BCE).**
>
> Built on a standalone C++20 fork of **RealityTransformer** (`OpenGL 4.6` · `GLSL 460` · `Jolt Physics v5.2.0` · `OpenUSD #usda 1.0` · `nanobind` Zero-Copy `PyTorch` → `ONNX Runtime`) paired with a parametric **Blender 5.3.1 MCP** procedural asset pipeline.

---

## Live Studio Gallery (`RealityTransformer Studio v1.2`)

| **Great Bath Nighttime (`21.8 h`) — Physical Hanging Terracotta Lamps** | **Playable Rigged Harappan Avatar (`[5]` / `[V]` / `[M]` City Map)** |
| :---: | :---: |
| ![Great Bath at Night with Physical 4-Spout Hanging Terracotta Oil Lamps, Flickering Wicks & Translucent Moonlit Water](images/v1.2/great_bath_hanging_lamps_v12.png) | ![GPU Skeletal Walk/Jog Rigged Harappan Avatar & Citizens on First Street with Branching Alpha-Cutout Neem Trees](images/v1.2/avatar_rigged_stride_v12.png) |
| *Authentic Mature Harappan 4-spout pinched terracotta oil lamps suspended by braided cords beneath the Great Bath colonnade beams, igniting automatically at dusk/night with animated wick flicker and warm `~2200 K` firelight over the moonlit pool.* | *GPU hardware-instanced skeletal limb skinning (hip/knee/ankle stride, counter-swinging elbows/arms, flowing *dhoti* hem, idle breathing & 4-beat Zebu gait), solid building colliders for NPCs & player, and top-right Viewport minimap (`[M]` to expand).* |

| **Seated Bullock-Cart Driver, Reins & Alpha-Cutout Branching Trees** | **Citadel Gate, Ramp & Bazaar Pedestal Oil Lamps (`20.8 h` Night)** |
| :---: | :---: |
| ![Seated Harappan Bullock-Cart Driver Holding Reins Behind Yoked Zebu with Realistic Branching Alpha-Cutout Neem Tree](images/v1.2/cart_driver_alpha_trees_v12.png) | ![Western Citadel Gate Bastions, Ramp Plaza & First Street Illuminated by Physical 4-Spout Pedestal Terracotta Lamps](images/v1.2/citadel_pedestal_lamps_v12.png) |
| *Turbaned Harappan drivers now pilot all 14 Jolt wheeled carts with wooden goads and taut rope reins to the yoked Zebu, passing multi-tier branching Pipal & Neem trees clothed in `1024×1024` RGBA transparent botanical leaf-sprig cards.* | *Every night glow across Mohenjo-daro radiates 1-to-1 from a physical hanging or brick-pedestal 4-spout Harappan terracotta lamp under the `27.32°N` Full Moon & 3D starfield.* |

---

## What's New in `v1.2` (Pass 1 → Pass 2)

* **Pass 1 — Seated Cart Driver, Alpha-Cutout Trees, Physical Harappan Oil Lamps & Solid Building Colliders (`6d8b5e4`):**
  * **Seated Bullock-Cart Driver & Reins (`bullock_cart_chassis.usda`, `1,252` tris):** Sculpted draped Harappan driver on the front *ekka* bench holding twin taut rope reins to the Zebu yoke and a wooden driving goad across all 14 Jolt carts.
  * **Realistic Alpha-Cutout Foliage & Branching Trees (`mat_library.py`, `gen_infra.py`, `usda_io.cpp`, `pbr_preview.{vert,frag}`, `pathtrace.comp`):** Replaced solid icosphere crowns with gnarled multi-tier trunks/branches and `1024×1024` RGBA transparent PNG botanical leaf-sprig cards (`foliage_pipal_cards_albedo.png` heart-shaped *Ficus religiosa* leaves + `foliage_neem_cards_albedo.png` serrated pinnate *Azadirachta indica* fronds) featuring alpha-cutout discard in both `RasterPBR` (with backlit leaf translucency & wind rustle) and `pathtrace.comp` (dappled leaf shadows), instanced via `UsdGeomPointInstancer` (`32`-tri leaf clusters).
  * **12 Physical Harappan Hanging & Pedestal Terracotta Oil Lamps (`lamp_hanging_harappan.usda`, `lamp_pedestal_harappan.usda`):** Modeled 4-corner pinched-spout terracotta *diya* bowls (suspended from the Great Bath colonnade beams by 3 braided cords + mounted on `1:2:4` brick pedestals at the Citadel Gate bastions, Ramp foot, and First Street crossroads) with day/night animated emissive flame wicks synchronized 1-to-1 with all 12 night light sources.
  * **Solid Building Colliders for All 220 NPCs & Playable Avatar (`IvcMohenjoDaroEnv::resolve_pedestrian_collisions_2d`):** Shared 2D collision solver covering all 33 Lower-Town residential blocks, all 14 Citadel houses, Granary, Assembly Hall, Great Bath sunken tank & outer precinct walls (leaving twin South entry portals open), Citadel revetment walls (leaving the Eastern Ramp open), lamp pedestals, and all roadside/landmark trees.
* **Pass 2 — GPU Skeletal Rigging & Top-Right Viewport Minimap / `[M]` City Map Overlay:**
  * **Hardware-Instanced GPU Skeletal Limb Skinning (`pbr_preview.vert`, `Entity.h`, `RasterInstanceGPU` SSBO binding 5):** Smooth multi-joint skeletal articulation on canonical rest-pose Blender rigs for the **Playable Harappan Avatar (`[5]`)**, all **220 citizens**, and all **14 yoked Zebu pairs** — full hip/knee/ankle stride, flowing *dhoti* hem blend, counter-swinging arms & elbows, `Shift`-jog lean, idle chest breathing, and 4-beat diagonal quadruped Zebu walking at zero extra draw calls.
  * **Top-Right Viewport Minimap & `[M]` Expandable Full-City Map (`MohenjoDaroMapOverlay.{h,cpp}`):** Floating top-right HUD minimap inside the 3D Viewport (auto-hidden in Path-Traced Photomodes `[3]`/`[4]`) tracking live Avatar/Camera arrow + FOV cone, 14 bullock carts, 220 citizens, trees, and lit night lamps; pressing **`[M]`** (or clicking the minimap) opens the full labeled Mohenjo-daro city map with a prominent **`X` Close** button (`M` / `Esc` also closes) and click-to-fast-travel landmark pins in Avatar mode.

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
* **`5`** — **Playable Harappan Avatar Mode (`RasterPBR`):** Spawn as a **Priest-King Elder**, **Harappan Merchant**, or **Indus Artisan** with GPU skeletal walk/jog/idle animation (`WASD` walk, `Left Shift` jog, `RMB` / `Q`/`E` orbit, scroll zoom, **`[V]`** toggle **3rd-Person Orbit ↔ 1st-Person Eye**). Carts brake, citizens yield, and all buildings have solid colliders.
* **`M`** — **Expand / Close Mohenjo-daro City Map:** Toggles the full labeled Mohenjo-daro map overlay from the compact top-right Viewport minimap (click **`X`**, press **`M`**, or press **`Esc`** to close; click landmark pins in Avatar mode to fast-travel).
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
