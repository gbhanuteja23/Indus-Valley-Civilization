# 02 — C++20 Engine, Instanced OpenUSD Loader & GLSL 460 Shaders

[← 01 Development Process](01-development-process-and-plan.md) · [Back to Main README](../README.md) · [03 Blender MCP Asset Pipeline →](03-blender-mcp-harappan-asset-pipeline.md)

This guide explains how the standalone C++20 engine loads a `529,974`-triangle city stage in **`2.40 seconds`** and renders it through two synchronized OpenGL 4.6 pipelines: **Real-Time Hardware-Instanced `RasterPBR`** and **Progressive GLSL 460 SAH-BVH Compute Path Tracing**.

---

## 1. Zero-Dependency OpenUSD (`#usda 1.0`) Instancing & Kit Deduplication

### `rt_usd` Parser Extensions (`cpp/rt_usd/`)
[`cpp/rt_usd/src/usda_io.cpp`](../cpp/rt_usd/src/usda_io.cpp) parses ASCII `#usda 1.0` stages without requiring a heavyweight monolithic USD C++ SDK build, supporting:
* **External & Internal Prim References:** `prepend references = @../assets/ivc/kits_usda/house_courtyard_2f.usda@` and internal prototype paths (`</World/Prototypes/...>`).
* **`UsdPrimType::PointInstancer`:** Parses `rel prototypes`, `int[] protoIndices`, `point3f[] positions`, `quatf[] orientations` (converting USD `(w, x, y, z)` quaternions into canonical `(x, y, z, w)`), and `float3[] scales`.
* **Indexed & Face-Varying UV Primvars:** Parses `texCoord2f[] primvars:st` + `int[] primvars:st:indices` exported by Blender 5.3.1.
* **`UsdPreviewSurface` + `UsdUVTexture` Material Graphs:** Resolves connected `diffuseColor` (sRGB albedo), `normal` (linear tangent-space normal map), `roughness` (linear scalar roughness), `ior`, `opacity`, and custom `bool inputs:shallowWater` / `float inputs:absorptionDensity` attributes.

### `StageManager` Prototype & Texture Caching (`cpp/rt_renderer/src/stage/StageManager.cpp`)
When [`scenes/mohenjo_daro_v1.usda`](../scenes/mohenjo_daro_v1.usda) loads:
1. **Single-Parse Kit Cache:** Each referenced `.usda` kit file in `assets/ivc/kits_usda/` is parsed **once** into an in-memory `CachedPrototype`, folding Blender's `/root` orientation (`rotateXYZ = (-90, 0, 0)`) into each `PrototypePart::localMatrix` in canonical right-handed **Y-up** meters (`1.0 unit = 1.0 m`).
2. **GPU Mesh & Texture Deduplication:** Unique geometry buffers are uploaded once (`57` unique OpenGL VAOs/VBOs total across the entire city!), and all `21` `1024×1024` PBR PNG maps are deduplicated by canonical `(filepath, is_srgb)` keys.
3. **Static Collider Extraction:** Any kit or `PointInstancer` prototype carrying `PhysicsCollisionAPI` automatically registers world-space oriented bounding boxes (`495` static urban colliders) for Jolt Physics queries.

---

## 2. Dual OpenGL 4.6 Rendering Pipelines

```mermaid
flowchart TD
    Scene["Canonical Y-up Scene\n57 Unique GPU Meshes · 4,280 Entities · 21 PBR Textures"]
    Ephemeris["SolarEphemeris (27.3242°N Sindh)\nUBO Binding 4: SolarAtmosphereUBO"]

    subgraph Raster["Mode 1: OpenGL 4.6 Hardware-Instanced RasterPBR (>350 FPS)"]
        Sort["Sort & Group Opaque Entities by (materialIdx, meshIdx)"]
        InstSSBO["Upload InstanceTransformGPU[] -> SSBO Binding 5"]
        SkyPass["sky_gradient.frag (Solar Disk + Mie Dust Band)"]
        OpaquePass["pbr_preview.vert/frag\nglDrawElementsInstanced (GGX + Oren-Nayar + Normal Maps)"]
        WaterPass["water_great_bath.frag\nDual-Attachment Ray-Distance Refraction & Beer-Lambert Absorption"]
        SkyPass --> OpaquePass --> WaterPass
    end

    subgraph PT["Mode 2: GLSL 460 Progressive Compute Path Tracer (Photomode)"]
        BVH["SAH-BVH Builder -> SSBOs 0..3\n(529,974 Triangles, BVH Depth 34)"]
        Comp["pathtrace.comp (8x8 Workgroups)\n32 Texture Units · NEE · Oren-Nayar · Dielectric Water IOR 1.333"]
        Accum["RGBA32F Progressive Accumulation + Optional A-Trous SVGF Denoiser"]
        BVH --> Comp --> Accum
    end

    Display["DisplayPass (ACES Filmic Tone Mapping & sRGB Gamma)"]

    Scene --> Sort
    Scene --> BVH
    Ephemeris --> Raster
    Ephemeris --> PT
    WaterPass --> Display
    Accum --> Display
```

### Pipeline A: Hardware-Instanced `RasterPBR` & Great Bath Shallow-Water Pass
* **Instanced Opaque Batching ([`RasterPreviewPass.cpp`](../cpp/rt_renderer/src/renderer/RasterPreviewPass.cpp)):**
  - Visible opaque entities are sorted by `(materialIndex, meshIndex)` so all instances of a house wall, roof, drain brick, bullock-cart wheel, or citizen body draw in a **single `glDrawElementsInstanced` call**.
  - Per-instance world and normal matrices stream from `InstanceBuffer` (`std430`, **SSBO binding 5**), indexed in [`pbr_preview.vert`](../cpp/rt_renderer/shaders/raster/pbr_preview.vert) via `u_InstanceBase + uint(gl_InstanceID)`.
  - [`pbr_preview.frag`](../cpp/rt_renderer/shaders/raster/pbr_preview.frag) evaluates cotangent-frame normal mapping, Cook-Torrance GGX microfacet specular, high-roughness kiln-brick diffuse shading, directional `27.32°N` sunlight + hemisphere sky/alluvial ground bounce, and exponential aerial dust-haze perspective.
* **Dual-Attachment Refractive Shallow Water ([`water_great_bath.frag`](../cpp/rt_renderer/shaders/raster/water_great_bath.frag)):**
  - The raster FBO attaches `RGBA32F` radiance at `location = 0` and `R32F` primary ray distance at `location = 1`.
  - After all opaque brick steps and tank floors render, `RasterPreviewPass` snapshots color + ray distance and draws `MaterialFlags::ShallowWater` surfaces (`GreatBath_Water` and `IndusRiverChannelWater`).
  - `water_great_bath.frag` synthesizes animated multi-wave capillary ripples, perturbs screen-space refraction UVs over the submerged brick treads, applies Beer-Lambert depth absorption $\mathbf{T}(d) = \exp(-\boldsymbol{\sigma}_a \cdot d_{\text{water}})$ with turquoise-silt extinction coefficients, and blends Schlick Fresnel (`IOR = 1.333`) sky and solar specular reflections:

![Live OpenGL 4.6 RasterPBR Great Bath Shallow-Water Pass](../images/RealityTransformer-Renders/Image4.png)

### Pipeline B: GLSL 460 Progressive Compute Path Tracer (`pathtrace.comp`)
When the user presses Hotkey **`3`** (*Great Bath Photomode*) or Hotkey **`4`** (*Pashupati Steatite Seal Inspector*), Studio locks the camera, pauses Jolt dynamic entity stepping, builds a Surface Area Heuristic Bounding Volume Hierarchy (**SAH-BVH**, `529,974` world-space triangles, depth `34`), and dispatches [`pathtrace.comp`](../cpp/rt_renderer/shaders/pathtracer/pathtrace.comp):
* **32-Slot Hardware Texture Sampling:** Queries `GL_MAX_COMPUTE_TEXTURE_IMAGE_UNITS` and binds all `21` Harappan PBR maps simultaneously (`u_MaterialTextures[32]`), Perturbing triangle shading normals via analytic UV-derivative tangent frames (`PerturbNormalFromTriangle`).
* **Physical Material Transport:**
  - *High-Roughness Masonry & Steatite:* Energy-conserving GGX specular + Oren-Nayar qualitative rough diffuse BSDF + Next Event Estimation (NEE) toward both emissive lights and the directional `27.32°N` solar disk cone.
  - *Dielectric Great Bath Water:* Evaluates exact dielectric Fresnel reflection/refraction (`IOR = 1.333`) across micro-rippled normals (`ApplyGreatBathWaterMicroRipple` with frozen phase during accumulation) and attenuates exiting ray throughput via volumetric Beer-Lambert absorption over the submerged brick stairs:

| **Hotkey `[3]` — Great Bath Compute Path-Traced (`136 SPP`)** | **Hotkey `[4]` — Pashupati Seal Compute Path-Traced (`110 SPP`)** |
| :---: | :---: |
| ![Great Bath Compute Path Tracing](../images/RealityTransformer-Renders/Image6.png) | ![Pashupati Seal Compute Path Tracing](../images/RealityTransformer-Renders/Image7.png) |

---

## 3. `27.3242°N` Sindh Solar Ephemeris & Alluvial Dust-Haze

[`SolarEphemeris.cpp`](../cpp/rt_renderer/src/scene/SolarEphemeris.cpp) computes physically grounded solar lighting for Mohenjo-daro's exact coordinates (`latitude = 27.3242°N`) as a function of local solar hour $h \in [0, 24)$ and day-of-year $D$:

1. **Solar Declination & Elevation:**
   $$\delta = 23.44^\circ \sin\!\left(\frac{360^\circ}{365}(284 + D)\right), \qquad \sin\alpha = \sin\phi\sin\delta + \cos\phi\cos\delta\cos\omega$$
   where $\phi = 27.3242^\circ$ and hour angle $\omega = 15^\circ(h - 12)$.
2. **Kasten-Young Atmospheric Airmass Extinction:**
   $$m = \frac{1}{\sin\alpha + 0.50572(\alpha^\circ + 6.07995)^{-1.6364}}$$
   Rayleigh + dry Sindh alluvial aerosol optical depth $\boldsymbol{\tau} = (0.09, 0.17, 0.34)\,T_{\text{dust}}\,m$ shifts direct sunlight smoothly from deep terracotta-amber at dawn (`06:00`) and late afternoon (`16:38`, see below) to crisp high-intensity white-gold at solar noon (`12:00`), uploaded every frame via `SolarAtmosphereUBO` (**UBO binding 4**).

![27.32N Afternoon Solar Disk and Suspended Sindh Alluvial Dust-Haze](../images/RealityTransformer-Renders/Image2.png)

---

## 4. `v1.1` Shader & Rendering Upgrades

### 4.1 WSLg D3D12 `glBlitNamedFramebuffer` + 8-Tap SSAO Contact Shadows
* **`0` OpenGL Errors on WSLg D3D12:** Replaced `glCopyImageSubData` in [`RasterPreviewPass.cpp`](../cpp/rt_renderer/src/renderer/RasterPreviewPass.cpp) with core OpenGL 4.6 DSA `glBlitNamedFramebuffer` for the refractive color/ray-distance snapshots, eliminating `GL_INVALID_OPERATION` spam on Windows WSLg while restoring live screen-space refraction.
* **Fast 8-Tap SSAO (`cpp/rt_renderer/shaders/post/ssao_apply.frag`):** Reuses `m_RefractSnapshotFBO` after the opaque geometry pass to project grounded ambient-occlusion contact shadows into wall-to-floor corners, staircases, doorway recesses, and beneath citizens and bullock carts.

### 4.2 True Beer-Lambert Depth Absorption, Dual-Scroll Caustics & Wet Waterline Bricks
* **Translucent Shallow Water (`water_great_bath.frag` & `pathtrace.comp`):**
  - Uses optical extinction $\boldsymbol{\sigma}_a = (0.55, 0.16, 0.12)\,\text{m}^{-1}$ so red wavelengths attenuate fastest over the `1.95 m` Great Bath depth while revealing all 10 submerged brick steps fading smoothly into luminous turquoise (`scatterColor = vec3(0.06, 0.24, 0.26)`).
  - Projects animated dual-scroll underwater **solar caustics** onto submerged steps and floor masonry (`pbr_preview.frag` + `water_great_bath.frag`) and dampens calm enclosed pool capillary ripples (`amp = 0.0065`).
  - **Path-Tracer TIR Fix:** Fixed Blender's downward-wound flat water-plane triangles (`geomN = (0, -1, 0)`) in `pathtrace.comp` via explicit `hit.frontFace = (rayDir.y < 0.0)`, pure dielectric `transmission = 1.0`, `TraceBVH(..., anyHit=false, ...)` water-pass solar shadow evaluation, and Preset `[3]` defaults (`maxBounces = 7`, `enableDenoiser = true`, `solarHour = 10.65 h`).
* **World-Y Capillary Waterline Brick Wetness (`pbr_preview.frag` & `pathtrace.comp`):** Within the Great Bath inner tank perimeter (`Y ∈ [7.06..7.48 m]`), damp rim bricks darken albedo by `38%` and drop roughness from `0.86` to `0.22` for crisp wet specular glints along the water edge.

| **`v1.1` Great Bath `RasterPBR` (Beer-Lambert + Caustics + SSAO)** | **`v1.1` Great Bath `PathTraced` (7 Bounces + A-Trous Denoiser)** |
| :---: | :---: |
| ![v1.1 Great Bath RasterPBR](../images/v1.1/great_bath_raster_v11.png) | ![v1.1 Great Bath PathTraced](../images/v1.1/great_bath_pathtraced_v11.png) |

### 4.3 24-Hour `27.32°N` Lunar Night Sky & Terracotta Oil-Lamp Pools
* Extended `SolarEphemeris` and `SolarAtmosphereUBO` across `0.00–23.99 h` with an opposite-phase Full Moon trajectory, procedural lunar Maria disk + 3D starfield (`sky_gradient.frag`), cool silver lunar water reflections (`water_great_bath.frag`), and 8 dusk-activated `~2200 K` Harappan terracotta oil-lamp / gateway brazier lights illuminating the Great Bath colonnade, Eastern Citadel Ramp, and First Street crossroads (`19.98 h` below):

![Mohenjo-daro at 19.98 h under Full Moon, Starfield and Warm 2200K Terracotta Oil Lamps](../images/v1.1/night_1998h_lunar_lamps.png)

---

**Next Guide:** [03 — Parametric Blender 5.3.1 MCP Asset Kit & Bipartite City Assembly →](03-blender-mcp-harappan-asset-pipeline.md)
