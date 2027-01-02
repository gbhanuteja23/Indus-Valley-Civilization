# 01 — Development Process, Engineering Plan & Historical Guardrails

[← Back to Main README](../README.md)

This document captures the end-to-end architectural plan, cross-OS execution setup, archaeological constraints, and key engineering challenges solved while building **Indus Valley Civilization (Mature Harappan c. 2500 BCE) Simulation v1.0**.

---

## 1. Project Goal & System Topology

The objective of v1.0 was to construct a historically grounded, real-time (`> 60 FPS`) and progressive compute path-traced simulation of **Mature Harappan Mohenjo-daro (c. 2500 BCE — Western Citadel & Eastern Lower Town)** as a completely standalone fork of `RealityTransformer`, while bridging **WSL2 Ubuntu 22.04** (C++20 / OpenGL 4.6 / Jolt Physics / PyTorch) with an active **Windows Host Blender 5.3.1 MCP** server.

```mermaid
flowchart LR
    subgraph WSL["WSL2 Ubuntu 22.04 (Standalone Workspace)"]
        GEN["tools/blender_ivc/*.py"]
        CITY["scripts/ivc_sim/build_city_usda.py"]
        USDA["scenes/mohenjo_daro_v1.usda\n+ assets/ivc/kits_usda/*.usda"]
        SIM["cpp/rt_sim_core\n(Jolt v5.2.0 Carts + 220-Citizen Graph)"]
        USD["cpp/rt_usd\n(#usda 1.0 + References + PointInstancer + UVs)"]
        PY["cpp/rt_py (_rt_core nanobind)\n+ ivc_world_model.py (PyTorch)"]
        REND["cpp/rt_renderer\n(OpenGL 4.6 Instanced PBR + GLSL 460 Path Tracer)"]
    end

    subgraph WIN["Windows Host (Mirrored Loopback 127.0.0.1:9876)"]
        BLENDER["Blender 5.3.1 + Official Blender Lab MCP"]
    end

    GEN -->|"path_bridge.py (D:\1-Projects\...)"| BLENDER
    BLENDER -->|"bpy.ops.wm.usd_export (Y-up, st UVs, PBR)"| USDA
    CITY --> USDA
    USDA --> USD
    USD --> SIM
    USD --> REND
    SIM <-->|"Zero-Copy float32 Tensors"| PY
    PY -->|"ivc_logistics_policy.onnx / Live UDP :5555"| REND
    SIM --> REND
```

---

## 2. Historical & Archaeological Accuracy Guardrails

Every architectural module, street dimension, material preset, and dynamic agent was filtered against archaeological findings from the **Mature Harappan Phase (c. 2600–1900 BCE)** at Mohenjo-daro (Sindh alluvial floodplain, `27.3242°N, 68.1375°E`):

| Archaeological Reference | Simulated v1.0 Counterpart |
| :---: | :---: |
| ![Mature Harappan Geographical Extent](../images/Indus_Valley_Civilization,_Mature_Phase_(2600-1900_BCE).png) | ![Simulated Bipartite Western Citadel & Eastern Lower Town](../images/RealityTransformer-Renders/Image1.png) |
| *Mature Harappan Phase (2600–1900 BCE) regional context along the Indus alluvial plain.* | *Bipartite Mohenjo-daro layout in `RealityTransformer Studio`: raised `+7.5 m` Western Citadel mound connected via ceremonial baked-brick ramp to the orthogonal Eastern Lower Town.* |

| Excavated Mohenjo-daro Masonry & Drainage | Simulated Citadel & Courtyard Urbanism |
| :---: | :---: |
| ![Excavated Mohenjo-daro Brick Architecture](../images/Mohenjo-daro.jpg) | ![Western Citadel Isometric View](../images/RealityTransformer-Renders/Image5.png) |
| *Excavated baked-brick walls, battered exteriors, and orthogonal street corridors at Mohenjo-daro.* | *Simulated battered `1:2:4` kiln-brick revetment walls, flat timber-and-mud roofs, internal open courtyards, and covered roadside drainage networks.* |

### Enforced Historical Constraints
1. **Standardized `1:2:4` Kiln-Fired Brick Proportions (`~7 × 14 × 28 cm`):** Synthesized directly into `KilnBrick_124` English-bond albedo, normal, and roughness maps, and respected across pier, stair-tread, drain-channel, and wall thicknesses.
2. **Battered Exterior Walls & Private Courtyard Orientation:** Lower-Town houses present austere, windowless battered baked-brick facades to the street to keep out dust and heat, opening inward onto shaded domestic courtyards with flat timber-rafter and alluvial-mud roofs.
3. **Orthogonal Grid & Gravity-Sloped Covered Municipal Drainage:** `9.0 m` North-South avenues (*First, Second, Third Streets* & *Western Boulevard*) intersect `3.0 m` East-West residential lanes. Vertical brick/terracotta wall chutes discharge domestic wastewater into roadside brick-lined drains covered with removable gypsum/limestone inspection slabs and intersection sedimentation soak-pits.
4. **Strict Exclusion of Anachronisms:**
   - **Zero** monumental royal palaces or dynastic temples.
   - **Zero** spoked chariot wheels (strictly solid 3-plank wooden *ekka* disc wheels pulled by humped *Bos indicus* Zebu bullocks).
   - **Zero** 2nd-century CE Kushan Buddhist stupa dome atop the Western Citadel mound (which post-dates the Mature Harappan period by ~2,600 years).

---

## 3. Chronological 4-Phase Development Process

### Phase 0 — Standalone Workspace Isolation & Cross-OS Blender MCP Bridge
* **Strict Upstream Isolation:** Cloned only core C++20/Python/CMake engine sources into `./`, stripping unrelated domain assets (`Mappls-world/`, fighter-jet airbase glTFs), caching offline CMake `FetchContent` sources (`JoltPhysics v5.2.0`, `GLFW 3.4`, `GLM 1.0.1`, `Dear ImGui v1.93.0-docking`, `tinyobjloader`, `nlohmann_json`), and building a dedicated CPython 3.11 `.venv` inside `./` so upstream `0-RealityTransformer` remained 100% untouched (`0` git diffs).
* **WSL2 ↔ Windows Host Blender 5.3.1 MCP Bridge:** Configured WSL2 `networkingMode=mirrored` so WSL connects directly to Windows Blender's MCP socket on `127.0.0.1:9876`, and built [`tools/blender_ivc/path_bridge.py`](../tools/blender_ivc/path_bridge.py) to translate POSIX `/mnt/d/...` paths into Windows `D:\...` paths (with an automatic non-UNC staging fallback) before calling `bpy.ops.wm.usd_export()`.

### Phase 1 — Engine Scaling, Instanced `.usda` Loader & GLSL 460 Harappan Shaders
* Scaled `JoltPhysicsBackend` from `128` rigid bodies to configurable multi-thousand-body urban capacities (`4,096` bodies, `16,384` body pairs, `8,192` contact constraints).
* Extended `rt_usd` and `StageManager` to parse `PointInstancer` arrays, cached external `@...@` `.usda` kit references, `primvars:st` indexed UVs, and `UsdUVTexture` PBR textures.
* Added hardware-instanced batching (`glDrawElementsInstanced`) in `RasterPreviewPass`, a dual-attachment screen-space refractive Great Bath shallow-water shader (`water_great_bath.frag`), `27.3242°N` Sindh solar ephemeris + alluvial dust-haze (`SolarEphemeris.cpp`), and matching dielectric water + Oren-Nayar masonry BSDFs in the GLSL 460 compute path tracer (`pathtrace.comp`).

### Phase 2 — Script-First Parametric Harappan Asset Kit (`tools/blender_ivc/`)
* Rather than building geometry through dozens of manual single-primitive turns, we authored deterministic Python generators (`mat_library.py`, `gen_great_bath.py`, `gen_houses.py`, `gen_infra.py`, `gen_agents_props.py`, `export_usda.py`) and executed them inside Windows Blender 5.3.1 via MCP.
* Exported `16` canonical Y-up `.usda` kits and `21` PBR texture maps, audited automatically by [`tools/blender_ivc/verify_kits.py`](../tools/blender_ivc/verify_kits.py) for triangle budgets, `(1, 1, 1)` applied transforms, and UV validity.

### Phase 3 — Procedural Bipartite Mohenjo-daro Assembly (`build_city_usda.py`)
* Authored [`scripts/ivc_sim/build_city_usda.py`](../scripts/ivc_sim/build_city_usda.py) to generate [`scenes/mohenjo_daro_v1.usda`](../scenes/mohenjo_daro_v1.usda) (`373` buildings + `462` street/drain/citadel modules = `835` hardware-instanced urban placements + `276` dynamic agents) and [`scenes/mohenjo_daro_navgraph.json`](../scenes/mohenjo_daro_navgraph.json).

### Phase 4 — Jolt Wheeled Bullock Carts, Zero-Copy `nanobind` PyTorch Policy & Studio Hotkeys
* Implemented [`rt::IvcMohenjoDaroEnv`](../cpp/rt_sim_core/include/rt_sim/ivc_mohenjo_daro_env.hpp) (`14` hinge-wheeled bullock carts + `220` daily-schedule citizens), bound zero-copy views in [`cpp/rt_py/bindings.cpp`](../cpp/rt_py/bindings.cpp), trained & exported [`assets/ivc/models/ivc_logistics_policy.onnx`](../assets/ivc/models/ivc_logistics_policy.onnx) via [`scripts/ivc_sim/ivc_world_model.py`](../scripts/ivc_sim/ivc_world_model.py), and wired hotkeys `1`–`4` plus the live `"Mohenjo-daro Simulation & Solar Ephemeris (27.3N)"` panel in [`cpp/rt_renderer/src/main.cpp`](../cpp/rt_renderer/src/main.cpp).

---

## 4. Key Engineering Challenges Solved During Development

1. **Preserving `GPULayoutVerifier` Shader ABI Contracts (`Bindings 0..3`):**
   - Existing engine runtime tests strictly verify byte sizes and member offsets on UBO bindings `0..3` and SSBO bindings `0..3` (and use SSBO binding `4` internally in the verifier probe shader). Placing `SolarAtmosphereUBO` at **UBO binding `4`** and `InstanceBuffer` at **SSBO binding `5`** preserved `100%` backward compatibility across all `M1–M3` OpenGL 4.6 tests.
2. **Excavating the Sunken Great Bath Basin in the Citadel Plateau Mesh:**
   - The Western Citadel plateau sits at `Y = +7.50 m`, while `Hero_GreatBath`'s sunken watertight basin descends `2.40 m` below deck (`Y = +5.12 m .. +7.52 m`). Subdividing `SindhFloodplainTerrain` around `X ∈ [-125, -111], Z ∈ [-55, -37]` and omitting the interior terrain quad ensured the `2.4 m` sunken staircase and dielectric water volume were never occluded by the mound surface.
3. **Expanding Compute Path-Tracer Texture Slots (`16` → `32`) & Micro-Relic Denoising:**
   - Across `7` Harappan material families (`3` PBR maps each = `21` textures), `pashupati_seal_{albedo,normal,roughness}.png` landed at texture indices `17..19`. Expanding `PathTracer` and `pathtrace.comp` from `16` to OpenGL 4.6's guaranteed `32` compute texture image units—and disabling the meter-scale A-Trous spatial filter during macro `3.2 cm` seal inspection—unlocked razor-sharp path-traced relief micro-shadows (`Image7.png`).
4. **Dual-GPU WSL2 Adapter Selection (`MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA`):**
   - On hybrid AMD iGPU + NVIDIA RTX dGPU laptops, WSL2 Mesa D3D12 can default to the integrated iGPU unless `MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA` is exported. Baking this into `scripts/run_ivc.sh` ensured automatic binding to the `NVIDIA GeForce RTX 5060 Laptop GPU` (`352.0 FPS` headless / smooth VSync-locked Studio).

---

## 5. `v1.1` Upgrade Process (Tracks A → B → C)

Following live user testing of `v1.0` on Windows WSLg, `v1.1` was planned and executed across three sequentially verified and committed tracks:

1. **Track A — Runtime Stability, Traffic Safety, Lunar Night & `World Model Studio` (`76a3b10`):**
   - Replaced `glCopyImageSubData` (which emitted `GL_INVALID_OPERATION` on WSLg D3D12) with core OpenGL 4.6 DSA `glBlitNamedFramebuffer`.
   - Eliminated bullock-cart off-road excursions, cart-through-citizen overlap, and Eastern Citadel Ramp pedestrian flickering via orthogonal 6-waypoint avenue routes, continuous `±4.35 m` brick-drain curb & tree-trunk Jolt colliders, `[chassis + draft pole + Zebu]` pedestrian safety-capsule braking, flush ramp geometry, and 2-pass `O(N)` spatial-hash crowd separation.
   - Extended `SolarEphemeris` to a full 24-hour (`0.00–23.99 h`) solar + opposite-phase lunar cycle with 8 dusk-activated `~2200 K` Harappan terracotta oil lamps and wired both `ivc_logistics_policy.onnx` and 3-head `ivc_crowd_dynamics_wm.onnx` into the top-left `World Model Studio` (`[P]` Play/Pause, `[N]` Step +1).
2. **Track B — Great Bath Realism, Beer-Lambert Water/Caustics, SSAO, Instanced Trees & Smooth Citizens (`f7e1a01`):**
   - Resolved the `v1.0` Great Bath path-traced cyan-blob artifact by fixing inverted Blender flat-water triangle winding (`hit.frontFace = (rayDir.y < 0.0)`), pure dielectric `transmission = 1.0`, `TraceBVH(..., anyHit=false, ...)` water-pass sun shadows, warm sunlit courtyard bounce, and defaulting Preset `[3]` to `maxBounces = 7` + A-Trous denoising.
   - Upgraded `hero_great_bath.usda` (`16,216` tris) with beveled piers, stepped sandstone plinths & capitals, dark teak corbel bolsters, sun-bleached deck tiles, pleated madder drapes, and World-Y waterline brick wetness; added 8-tap `SSAO` contact shadows, `UsdGeomPointInstancer` indigenous Pipal/Neem trees + foliage clusters (`972` total urban instances), 3 smooth lofted citizen archetypes, and seamless 3D-lofted Zebu bullocks.
3. **Track C — Interactive 1st/3rd-Person Playable Harappan Avatar (`8ea3df7`):**
   - Added Hotkey `[5]` (`--preset 5`) playable exploration across Mohenjo-daro with `[V]` 3rd-Person Orbit ↔ 1st-Person Eye toggle, 3 selectable Harappan avatars (`Priest-King Elder`, `Harappan Merchant`, `Indus Artisan`), spring-arm camera & city/ramp/tree collision, and live reciprocal cart braking and citizen yielding.

---

**Next Guide:** [02 — C++20 Engine, Instanced OpenUSD Loader & GLSL 460 Shaders →](02-engine-rendering-and-usd-architecture.md)
