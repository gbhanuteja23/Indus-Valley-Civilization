# Indus Valley Civilization (Mature Harappan c. 2500 BCE) — Mohenjo-daro Simulation v1.0

![Mohenjo-daro Bipartite Citadel & Lower Town Live Simulation in RealityTransformer Studio](images/RealityTransformer-Renders/Image1.png)

> **Real-Time OpenGL 4.6 Hardware-Instanced PBR + Progressive GLSL 460 Compute Path-Traced Urban, Hydraulic, Physics & Neural Crowd-Logistics Simulation of Mature Harappan Mohenjo-daro (c. 2600–1900 BCE).**
>
> Built on a standalone C++20 fork of **RealityTransformer** (`OpenGL 4.6` · `GLSL 460` · `Jolt Physics v5.2.0` · `OpenUSD #usda 1.0` · `nanobind` Zero-Copy `PyTorch` → `ONNX Runtime`) paired with a parametric **Blender 5.3.1 MCP** procedural asset pipeline.

---

## Live Studio Gallery (`RealityTransformer Studio v1.0`)

| **Bipartite Urban Grid & 27.32°N Solar Ephemeris** | **Dawn Bullock-Cart Logistics & Covered Brick Drains** |
| :---: | :---: |
| ![27.32N Afternoon Sun & Alluvial Dust-Haze over Central Avenue](images/RealityTransformer-Renders/Image2.png) | ![Wheeled Zebu Bullock Carts, Covered Drains & Citizens Approaching Citadel Ramp](images/RealityTransformer-Renders/Image3.png) |
| *Late-afternoon sun (`16.63 h`, `27.32°N` Sindh ephemeris) and suspended alluvial dust-haze looking West down the `9.0 m` Central Avenue toward the `+7.5 m` Western Citadel.* | *Morning (`08.20 h`) Jolt hinge-wheeled zebu bullock carts hauling grain & terracotta jars between covered roadside brick drains (with removable gypsum inspection slabs) and walking citizens.* |

| **The Great Bath Precinct (Live OpenGL 4.6 `RasterPBR`)** | **The Great Bath (GLSL 460 Compute Path-Traced Photomode)** |
| :---: | :---: |
| ![Great Bath Live RasterPBR with Citizens & Eastern Supply Well](images/RealityTransformer-Renders/Image4.png) | ![Great Bath Progressive GLSL 460 Compute Path Tracing](images/RealityTransformer-Renders/Image6.png) |
| *Real-time `RasterPBR` view (`09.82 h`) showing dawn/morning precinct activity, screen-space refractive water, and the double-walled cylindrical brick supply well in the eastern chamber.* | *Hotkey `[3]` progressive GLSL 460 compute path tracing (`5` bounces, NEE + Oren-Nayar): `1:2:4` kiln-brick colonnade piers, dressed gypsum rim coping, `IOR = 1.333` Fresnel sky reflections, and Beer-Lambert absorption over 10 submerged brick steps & bottom foot-ledge.* |

| **Western Citadel Isometric Architecture (`12.08 h` Noon)** | **Hotkey `[4]` Carved Steatite Pashupati Seal Inspector (PT)** |
| :---: | :---: |
| ![Western Citadel Great Bath Sky-Court, Battered Revetment Walls & Lower Town](images/RealityTransformer-Renders/Image5.png) | ![Path-Traced Grazing-Light Inspection of 3.2cm Carved Steatite Pashupati Seal](images/RealityTransformer-Renders/Image7.png) |
| *Strict Mature Harappan urban form: battered baked-brick revetment walls, rectangular bastion towers, flat timber-and-mud roofs, open Great Bath lightwell, and orthogonal Lower Town insulae (zero anachronistic palaces, temples, or 2nd-century CE Kushan stupa dome).* | *Close-up GLSL 460 compute path-traced inspection (`14.35 h` grazing sunlight) of the `3.2 cm × 3.2 cm × 0.8 cm` carved steatite Pashupati Seal (`2,172` tris + `1024×1024` normal/albedo maps baked from `Shiva_Pashupati.jpg`).* |

---

## Key Features & How It Works

1. **Historically Grounded Mature Harappan Urbanism (c. 2500 BCE):**
   - **1:2:4 Baked-Brick Metrology:** Procedural English/stretcher-bond kiln brick (`~7 × 14 × 28 cm`), alluvial mud plaster, bitumen waterproofing (`2.5 cm` Great Bath damp-proof jacket), dressed gypsum mortar, teak roof rafters, wheel-thrown red-slip terracotta jars, and alkali-fired carved steatite.
   - **Bipartite City & Gravity-Sloped Drainage (`scenes/mohenjo_daro_v1.usda`):** Raised `+7.50 m` Western Citadel mud-brick platform (`Hero_GreatBath`, ventilated multi-bay `Citadel_GranaryWarehouse`, `Citadel_PillaredAssemblyHall`, twin-towered Eastern Ceremonial Ramp) + orthogonal Eastern Lower Town (`4` `9.0 m` N-S avenues, Central E-W trade avenue, `10` shaded `3.0 m` E-W lanes, `373` instanced courtyard houses & pottery workshops, and `462` street/drain/citadel modules graded on a continuous `~0.22%` gravity slope into intersection sedimentation soak-pits).
2. **Hybrid Dual-Pipeline OpenGL 4.6 Renderer (`cpp/rt_renderer/`):**
   - **Real-Time Hardware-Instanced `RasterPBR`:** Deduplicates external OpenUSD `.usda` kit references and `PointInstancer` prototypes into `57` unique GPU VAOs across `4,280` scene entities (`529,974` triangles), batched via `glDrawElementsInstanced` + a dual-attachment screen-space refractive shallow-water pass (`water_great_bath.frag`).
   - **Progressive GLSL 460 Compute Path Tracer (`pathtrace.comp`):** Full SAH-BVH compute ray tracer with Next Event Estimation (NEE), Russian Roulette, Oren-Nayar high-roughness masonry diffuse BSDF, 32-slot PBR texture/normal/roughness sampling, dielectric micro-ripple water refraction + Beer-Lambert absorption, and optional A-Trous SVGF denoising.
   - **`27.3242°N` Sindh Solar Ephemeris (`SolarEphemeris.cpp`):** Exact latitude-accurate sun elevation/azimuth, Kasten-Young airmass atmospheric extinction, and interactive alluvial dust-haze turbidity from dawn (`04:30`) to dusk (`19:30`).
3. **Jolt Physics Wheeled Bullock Carts & Zero-Copy `nanobind` PyTorch World Model:**
   - **Headless C++20 `rt::IvcMohenjoDaroEnv` (`Jolt Physics v5.2.0`):** Simulates `495+` static city colliders, `14` articulated zebu bullock carts (`28` `HingeConstraint` solid 3-plank wooden *ekka* wheels with axle drive torque, right-hand `+1.45 m` avenue lane passing, and headway braking), and `220` Harappan citizens routed across a `44`-node street/ramp graph following a solar daily schedule (*Dawn wells & Great Bath* → *Midday bazaar/granary trade* → *Dusk domestic courtyards*).
   - **Zero-Copy `nanobind` ↔ PyTorch → C++ ONNX Runtime:** `_rt_core.IvcMohenjoDaroSim` exposes C++ `float32` state buffers directly to PyTorch (`torch.from_numpy` with zero memory copy) to train `HarappanLogisticsPolicyNet` (`[B, 130] → [B, 28]`) and `HarappanCrowdDynamicsModel`, exporting `assets/ivc/models/ivc_logistics_policy.onnx` (opset 17) for zero-VRAM C++ `rt::OnnxPolicyRunner` inference inside Studio (plus live 60 Hz UDP `StateBridge` streaming on `127.0.0.1:5555`).

---

## v1.0 Benchmark & Verification Scorecard

| Metric | Target Gate | v1.0 Measured Result |
| :--- | :--- | :--- |
| **OpenUSD City Stage Load (`mohenjo_daro_v1.usda`)** | `< 3.0 s` | **`2.40 s` (`2,400.88 ms`)** (`310` prims → `57` GPU meshes, `4,280` entities, `495` colliders) |
| **OpenGL 4.6 `RasterPBR` Frame Rate (1280×720, Live Jolt + ONNX)** | `> 60 FPS` | **`352.0 FPS`** sustained headless (`~58–60 FPS` VSync-locked in interactive Studio on `RTX 5060 Laptop GPU`) |
| **Total GPU VRAM Footprint (`nvidia-smi`)** | `< 4.0 GB` | **`1.80 GB`** total system VRAM (`< 250 MB` dedicated engine textures/buffers; `0 MB` VRAM for CPU ONNX policy) |
| **Blender `.usda` Asset Kit Triangle Budgets** | `< 25k` Great Bath / `< 3k` house | Great Bath: **`3,584` tris** · Houses/Workshops: **`816–1,668` tris** · Pashupati Seal: **`2,172` tris** (`16/16` kits PASS) |
| **10-Minute (`36,000`-Step @ 60 Hz) Jolt + PyTorch Soak** | `0` NaNs / stable wheel hinges | **`1,034.1 steps/s`** · **`0.2 mm` (`0.0002 m`)** max wheel-hinge drift · `all_transforms_finite = true` |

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
* **`1`** — **Citadel & Lower Town Free-Fly (`RasterPBR`):** Unlocks `RMB + WASD/QE` (+ `Left Shift` boost) aerial navigation across the entire bipartite mound and Lower Town grid.
* **`2`** — **First Street Citizen Walk (`RasterPBR`):** Ground-clamped Harappan eye-level (`1.72 m`) walk mode beside covered roadside brick drains, inspection slabs, and passing zebu bullock carts (including walking up the Eastern Citadel Ramp).
* **`3`** — **Great Bath Compute Path-Traced Photomode (`PathTraced`):** Locks camera and pauses dynamic agents over the `12 × 7 × 2.4 m` watertight tank for progressive multi-bounce GLSL 460 path-traced convergence.
* **`4`** — **Pashupati Steatite Seal Inspector (`PathTraced`):** Macro grazing-sunlight (`14.35 h`) path-traced relic view of the `3.2 cm × 3.2 cm × 0.8 cm` carved steatite seal.
* **Docked Panel (`Mohenjo-daro Simulation & Solar Ephemeris (27.3N)`):** Scrub **Solar Hour (`04:30 – 19:30`)**, toggle **Auto-Advance Harappan Daily Cycle**, adjust **Alluvial Dust-Haze & Turbidity**, and inspect live bullock-cart & citizen schedule counts.

### Additional CLI Workflows
```bash
# Regenerate procedural bipartite Mohenjo-daro OpenUSD stage & navigation graph
./scripts/run_ivc.sh rebuild-city

# Train zero-copy nanobind PyTorch Harappan logistics policy, export ONNX & run 10-min Jolt soak
./scripts/run_ivc.sh train-policy

# Stream external Python/PyTorch world-model poses live into Studio over UDP (127.0.0.1:5555)
./scripts/run_ivc.sh stream-bridge --stream-seconds 60

# Render all 4 camera/photomode presets headlessly at 1600x900 (512 SPP for Presets 3 & 4)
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

To keep this README concise, the full engineering blueprint, development process, shader/USD internals, Blender MCP procedural modeling pipeline, and physics/world-model verification are documented in four dedicated guides:

1. [**01 — Development Process, Engineering Plan & Historical Guardrails**](docs/01-development-process-and-plan.md)
   *End-to-end chronological build narrative, upstream isolation architecture, WSL2 ↔ Windows Blender 5.3.1 MCP bridge setup, archaeological constraints, and key engineering problems solved during development.*
2. [**02 — C++20 Engine, Instanced OpenUSD Loader & GLSL 460 Shaders**](docs/02-engine-rendering-and-usd-architecture.md)
   *How `rt_usd`, `StageManager`, hardware-instanced `RasterPBR`, the Great Bath shallow-water pass, the 32-texture GLSL 460 SAH-BVH compute path tracer, and `27.32°N` Sindh solar ephemeris work under the hood.*
3. [**03 — Parametric Blender 5.3.1 MCP Asset Kit & Bipartite City Assembly**](docs/03-blender-mcp-harappan-asset-pipeline.md)
   *Deep-dive into `tools/blender_ivc/*.py`, procedural `1:2:4` brick & PBR texture synthesis, `Shiva_Pashupati.jpg` relief displacement & normal baking, triangle budgets across all 16 `.usda` kits, and gravity-sloped urban drainage generation.*
4. [**04 — Jolt Wheeled Bullock-Cart Physics, `nanobind` PyTorch Policy & v1.0 Verification**](docs/04-jolt-physics-pytorch-world-model-and-verification.md)
   *How `IvcMohenjoDaroEnv`, Jolt `HingeConstraint` cart dynamics, the 220-citizen daily schedule graph, zero-copy `nanobind` PyTorch → ONNX training, UDP `StateBridge`, and Gates `1`–`4` verification work.*

---

## Repository Layout

```text
0-Indus-Valley-Civilization/
├── CMakeLists.txt                  # Root C++20 CMake build (offline FetchContent fallback support)
├── run_ivc.ps1                     # Windows PowerShell launcher into WSLg NVIDIA OpenGL 4.6 Studio
├── scripts/
│   ├── run_ivc.sh                  # Unified CLI (studio | train-policy | stream-bridge | rebuild-city | render-presets)
│   └── ivc_sim/
│       ├── build_city_usda.py      # Procedural bipartite Citadel + Lower Town + drainage OpenUSD assembler
│       └── ivc_world_model.py      # Zero-copy nanobind PyTorch policy trainer, ONNX exporter & 10-min Jolt soak
├── cpp/
│   ├── rt_sim_core/                # Headless C++20 Jolt Physics v5.2.0 backend & IvcMohenjoDaroEnv
│   ├── rt_usd/                     # Zero-dependency ASCII OpenUSD (#usda 1.0) parser, PointInstancer & UDP StateBridge
│   ├── rt_inference/               # CPU ONNX Runtime C++20 policy & world-model runner (zero GPU VRAM)
│   ├── rt_py/                      # nanobind zero-copy Python 3.11 extension (_rt_core)
│   └── rt_renderer/                # OpenGL 4.6 Instanced PBR, GLSL 460 Compute Path Tracer, 27.3N Ephemeris & ImGui Studio
├── shaders -> cpp/rt_renderer/shaders
├── tools/
│   ├── blender_ivc/                # Deterministic bpy generators executed over Windows Blender 5.3.1 MCP
│   ├── verify_gate1_instancing.py  # Gate 1 500-instance hardware batching & shallow-water verifier
│   └── verify_gates_v1.py          # Gate 3 & Gate 4 NVIDIA RTX FPS/VRAM benchmark & 512-SPP renderer
├── assets/ivc/
│   ├── kits_usda/                  # 16 canonical Y-up Harappan .usda architectural, vehicle, citizen & seal kits
│   ├── textures/                   # 21 seamless 1024x1024 PBR maps (albedo, normal, roughness)
│   ├── models/                     # Trained opset-17 ivc_logistics_policy.onnx
│   └── refs/                       # Archaeological reference photographs & Mature Harappan map
├── scenes/
│   ├── mohenjo_daro_v1.usda        # Full bipartite Mohenjo-daro simulation stage (373 buildings, 462 infra, 276 agents)
│   └── mohenjo_daro_navgraph.json  # Street graph, bullock-cart routes, static block colliders & camera presets
├── images/
│   ├── RealityTransformer-Renders/ # Live Windows WSLg Studio captures (Image1.png .. Image7.png)
│   └── *.jpg / *.png               # Historical & archaeological reference imagery
└── docs/                           # Modular technical & historical documentation (01..04)
```

---

## License

Licensed under the [Apache License 2.0](LICENSE).
