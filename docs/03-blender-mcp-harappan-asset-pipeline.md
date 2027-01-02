# 03 — Parametric Blender 5.3.1 MCP Asset Kit & Bipartite City Assembly

[← 02 Engine & Shaders](02-engine-rendering-and-usd-architecture.md) · [Back to Main README](../README.md) · [04 Jolt Physics & PyTorch World Model →](04-jolt-physics-pytorch-world-model-and-verification.md)

All 3D architectural, infrastructure, vehicle, crowd, and archaeological relic assets in `assets/ivc/kits_usda/` were generated deterministically via Python scripts under [`tools/blender_ivc/`](../tools/blender_ivc/) executed across the **WSL2 ↔ Windows Blender 5.3.1 MCP** bridge.

---

## 1. Procedural Harappan PBR Material Library (`mat_library.py`)

[`tools/blender_ivc/mat_library.py`](../tools/blender_ivc/mat_library.py) synthesizes `21` seamless `1024×1024` PBR PNG maps (`_albedo.png`, `_normal.png`, `_roughness.png`) in NumPy/Blender and wires `UsdPreviewSurface`-compliant `Principled BSDF` shader graphs:

| Material Name | Archaeological Role | Key Physical Parameters |
| :--- | :--- | :--- |
| **`KilnBrick_124`** | `1:2:4` (`7×14×28 cm`) English-bond kiln-fired Harappan masonry | High roughness (`0.84–0.92`), per-brick iron-oxide hue jitter, recessed mortar normal grooves |
| **`MudPlaster_Alluvial`** | Exterior/upper-story Sindh alluvial silt & chaff mud plaster | Warm buff-ochre albedo, fine trowel micro-relief, roughness `0.88` |
| **`Gypsum_Mortar`** | Dressed white-buff gypsum coping slabs & drain inspection covers | Roughness `0.76`, subtle crystalline grain |
| **`Bitumen_Seal`** | `2.5 cm` natural bitumen waterproofing jacket inside Great Bath walls | Dark asphaltic tone, semi-matte waterproof sheen (`roughness 0.42`) |
| **`Teak_Timber`** | Flat roof rafters, door lintels, and solid 3-plank *ekka* cart wheels | Directional wood grain normal & roughness maps (`roughness 0.72`) |
| **`Terracotta_Pottery`** | Wheel-thrown red-slip water/grain storage jars & drain chutes | Warm red-terracotta slip, roughness `0.62` |
| **`Steatite_Pashupati_Seal`** | Fired alkali-glazed carved steatite (`3.2 × 3.2 × 0.8 cm` intaglio seal) | `IOR 1.56`, roughness `0.36`, displaced + normal-baked from `Shiva_Pashupati.jpg` |
| **`GreatBath_Water`** | `1.95 m`-deep Great Bath tank & Indus river shallow water | `IOR 1.333`, `shallowWater = true`, `absorptionDensity = 0.85` |

---

## 2. Archaeological Reference → Simulated Asset Fidelity

### Hero Precinct: The Great Bath (`gen_great_bath.py` → `hero_great_bath.usda`)
Modeled in [`tools/blender_ivc/gen_great_bath.py`](../tools/blender_ivc/gen_great_bath.py) at **`3,584` triangles** (well within the `< 25,000`-triangle budget):
* **Sunken Watertight Tank (`12.0 m` N-S × `7.0 m` E-W × `2.4 m` deep):** Double baked-brick lining walls sandwiching the `Bitumen_Seal` damp-proof layer, dressed `Gypsum_Mortar` rim coping, and subdivided water plane at `-0.45 m` below deck (`1.95 m` water depth).
* **Northern & Southern Brick Staircases (`10` treads each):** Framed by masonry cheek walls and terminating at the historically documented full-width masonry **foot-ledge** spanning the base of the stairs.
* **22-Pier Rectangular Brick Colonnade & Verandah:** Battered `0.76 × 0.76 m` brick piers (`3.92 m` high) supporting `Teak_Timber` architraves, cross-rafters, and flat `MudPlaster_Alluvial` verandah roofs around an open central sky-court.
* **Hydraulic Supply & Drainage:** Double-walled cylindrical baked-brick supply well in the eastern chamber + masonry intake channel + `1.8 m`-tall **corbelled-arch brick outlet culvert** at the southwest corner.

| **Excavated Great Bath at Mohenjo-daro** | **Simulated `hero_great_bath.usda` (Compute Path-Traced)** |
| :---: | :---: |
| ![Excavated Great Bath Reference](../images/Mohenjo-daro-great-bath.jpg) | ![Path-Traced Great Bath in Studio](../images/RealityTransformer-Renders/Image6.png) |

### Close-Up Relic: The Pashupati Steatite Seal (`gen_agents_props.py` → `relic_pashupati_seal.usda`)
In [`tools/blender_ivc/gen_agents_props.py`](../tools/blender_ivc/gen_agents_props.py), `_build_relic_pashupati_seal()`:
1. Loads [`assets/ivc/refs/Shiva_Pashupati.jpg`](../assets/ivc/refs/Shiva_Pashupati.jpg), computes smoothed luminance & local cavity relief contrast, and bakes `pashupati_seal_{albedo,normal,roughness}.png`.
2. Displaces a `31 × 31` subdivided front steatite face (`±0.95 mm` physical geometric relief + tangent-space micro-normals) on an exact **`3.2 cm × 3.2 cm × 0.8 cm`** slab (`2,172` triangles), mounted at a `28°` tilt atop a sunlit brick carver's plinth east of the Great Bath for Hotkey `[4]` inspection:

| **Original Excavated Pashupati Seal (`DK-12050` / `M-304`)** | **Simulated `relic_pashupati_seal.usda` (Hotkey `[4]` Path-Traced)** |
| :---: | :---: |
| ![Original Pashupati Seal Reference](../images/Shiva_Pashupati.jpg) | ![Path-Traced Pashupati Seal in Studio](../images/RealityTransformer-Renders/Image7.png) |

---

## 3. Complete `16`-Kit OpenUSD Inventory (`assets/ivc/kits_usda/`)

Audited automatically by [`tools/blender_ivc/verify_kits.py`](../tools/blender_ivc/verify_kits.py) (`16/16` kits verified with `1.0` applied scale, outward normals, and valid `primvars:st` UVs):

| `.usda` Kit File | Triangles | Budget | Description |
| :--- | ---: | ---: | :--- |
| `hero_great_bath.usda` | `3,584` | `25,000` | `12×7×2.4 m` sunken watertight tank, N/S stairs + foot-ledges, 22-pier colonnade, eastern double-ring supply well, SW corbelled drain |
| `house_small_1f.usda` | `816` | `3,000` | `8.4×10.2 m` 1-story courtyard dwelling: battered blank brick street wall, recessed timber doorway, open court, flat roof, storage jars |
| `house_courtyard_2f.usda` | `852` | `3,000` | `11.8×13.6 m` 2-story residence: courtyard brick stair, upper timber gallery, clerestory grilles, vertical street-wall terracotta drain chute |
| `house_merchant_2f.usda` | `976` | `3,000` | `14.0×15.8 m` affluent 2-story merchant house: private brick-lined courtyard well, paved bathing platform, covered entry vestibule |
| `workshop_pottery.usda` | `1,668` | `3,000` | `10.4×12.0 m` artisan quarter workshop: circular updraft brick pottery kiln, timber drying racks, stacked wheel-thrown red-ware vessels |
| `street_ns_main_9m.usda` | `492` | `1,500` | `9.0×12.0 m` main N-S avenue segment flanked by twin covered baked-brick municipal drains & removable gypsum inspection slabs |
| `street_ew_lane_3m.usda` | `252` | `1,500` | `3.0×12.0 m` shaded E-W residential lane with single covered brick drain channel & inspection covers |
| `drain_soak_pit.usda` | `96` | `800` | Brick-lined intersection sedimentation trap & masonry soak-pit |
| `citadel_wall_battered.usda` | `72` | `1,000` | `12.0 m` battered baked-brick revetment wall module retaining the `+7.5 m` Western Citadel mud-brick core |
| `citadel_bastion_tower.usda` | `72` | `1,000` | Rectangular projecting baked-brick defensive/retaining bastion tower with crenellated parapet |
| `citadel_granary_hall.usda` | `516` | `4,000` | Multi-bay ventilated brick podium warehouse / pillared assembly hall with air-duct channels & strictly flat timber-and-mud roof |
| `bullock_cart_chassis.usda` | `552` | `2,000` | Harappan wooden H-frame *ekka* chassis with vertical stake rails, draft pole, burlap grain sacks & terracotta trade jars |
| `bullock_cart_wheel.usda` | `232` | `1,000` | Solid 3-plank wooden disc wheel (`R = 0.52 m`) with transverse batten cleats, centered at `(0,0,0)` around `+X` axle for Jolt hinge spin |
| `zebu_proxy.usda` | `420` | `1,500` | Yoked pair of humped *Bos indicus* Zebu draft bullocks with curved horns, dewlap & wooden neck yoke |
| `citizen_harappan.usda` | `132` | `800` | Low-poly (`1.68 m`) Harappan citizen in draped cotton *dhoti*, left-shoulder shawl, hair bun & fillet headband |
| `relic_pashupati_seal.usda` | `2,172` | `3,000` | `3.2×3.2×0.8 cm` displaced & normal-baked carved steatite Pashupati Seal |

---

## 4. Procedural Bipartite City & Drainage Assembly (`build_city_usda.py`)

[`scripts/ivc_sim/build_city_usda.py`](../scripts/ivc_sim/build_city_usda.py) deterministically assembles [`scenes/mohenjo_daro_v1.usda`](../scenes/mohenjo_daro_v1.usda) (`seed = 2500`) without duplicating raw mesh buffers:
1. **Graded Floodplain & Indus Channel (`SindhFloodplainTerrain`):** `1.0 km × 0.96 km` graded alluvial plain with protective Harappan flood-control mud-brick bunds (`+1.15 m`), depressed eastern Indus river channel (`-2.20 m`), excavated Great Bath cut, and `+7.50 m` Western Citadel mound (`X ∈ [-184, -66] m, Z ∈ [-136, +136] m`).
2. **Western Citadel Civic Precinct:** Battered perimeter revetment walls & `13` rectangular bastion towers (including twin Eastern Gate towers), `9.57°` ceremonial baked-brick bullock-cart ramp, `Hero_GreatBath`, `Citadel_GranaryWarehouse`, `Citadel_PillaredAssemblyHall`, `14` flat-roofed civic/college residences, and the sunlit `Relic_Pashupati_Seal_Display` plinth.
3. **Eastern Lower Town & Gravity-Sloped Drainage (`MohenjoDaroUrbanInstancer`):**
   - `4` N-S `9.0 m` avenues (`X = -18, +46, +122, +198 m`), `1` Central E-W `9.0 m` trade avenue (`Z = 0 m`), and `10` E-W `3.0 m` residential lanes (`Z = ±40..±192 m`).
   - Continuous monotonic elevation function `drain_grade_y(x, z)` dropping smoothly from `+0.56 m` in the northwest to `0.00 m` at the southeastern outfall culverts (`~0.22%` hydraulic grade), with `44` `drain_soak_pit` traps at every avenue-lane junction.
   - `359` Lower-Town + `14` Citadel buildings = **`373` buildings** + **`462` infrastructure placements** + **`137` indigenous tree & instanced leaf-cluster placements** = **`972` `UsdGeomPointInstancer` instances** (`larger 2F merchant houses` clustered along First Street & Central Avenue; `pottery workshops` concentrated in the eastern artisan quarter near the river bund).

---

## 5. `v1.1` Blender 5.3.1 MCP Asset Overhaul (`22/22` Kits PASS)

All PBR exports in [`tools/blender_ivc/mat_library.py`](../tools/blender_ivc/mat_library.py) and [`tools/blender_ivc/export_usda.py`](../tools/blender_ivc/export_usda.py) enforce strict color-space separation (`sRGB` for Base Color maps, `Non-Color` for Normal and Roughness maps) across `19` baked `1024×1024` textures and `22` `.usda` kits:

| `v1.1` Upgraded / New `.usda` Kit | Triangles | Key Architectural & Organic Enhancements |
| :--- | ---: | :--- |
| `hero_great_bath.usda` | `16,216` | Beveled `2.2 cm` brick piers, stepped sandstone plinths & capitals, sandstone horizontal tie-courses, dark teak corbel bolsters, overhanging gypsum coping, bleached `Sandstone_Bleached_Tiles` deck contrasting against damp inner tank brick, pleated `Harappan_Madder_Cloth` inner gallery drapes, verandah benches & terracotta amphorae |
| `tree_pipal_harappan.usda` | `620` | Indigenous sacred Pipal (*Ficus religiosa*) gnarled multi-branch trunk & root flare; tagged as Jolt road-edge obstacle collider |
| `tree_neem_harappan.usda` | `382` | Indigenous Neem (*Azadirachta indica*) slender avenue shade tree lining Western Blvd (`X = -23.8`), Third Street (`X = +203.8`), public wells & courtyards |
| `tree_leaf_cluster_harappan.usda` | `80` | Low-poly clustered Harappan canopy cards instanced via OpenUSD `UsdGeomPointInstancer` (`MohenjoDaroUrbanInstancer`) for minimal draw-call overhead |
| `citizen_priest_elder.usda` | `800` | Smooth lofted draped Harappan elder/priest-king silhouette in trefoil-inspired ivory wrap with fillet headband (also playable Avatar `0`) |
| `citizen_merchant.usda` | `620` | Smooth lofted merchant archetype in ochre-ochre/cream draped tunic & shoulder wrap (also playable Avatar `1`) |
| `citizen_artisan.usda` | `780` | Smooth lofted artisan archetype in terracotta-madder draped attire with bangles & chignon bun (also playable Avatar `2`) |
| `zebu_proxy.usda` | `1,444` | Seamless 3D-lofted (`_add_lofted_curve_3d`) humped *Bos indicus* Zebu draft bullock pair with curved lyre horns, dewlap & timber neck yoke |

![v1.1 Western Citadel, Eastern Ramp & UsdGeomPointInstancer Indigenous Harappan Trees](../images/v1.1/citadel_lowertown_trees_v11.png)

---

**Next Guide:** [04 — Jolt Wheeled Bullock-Cart Physics, `nanobind` PyTorch World Model & Playable Avatar →](04-jolt-physics-pytorch-world-model-and-verification.md)
