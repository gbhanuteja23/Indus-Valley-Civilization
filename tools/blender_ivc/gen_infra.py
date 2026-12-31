"""Harappan Urban Infrastructure & Western Citadel Module Generator.

Generates 6 canonical .usda modules centered at (0, 0, 0):
  1. `street_ns_main_9m.usda`    (9.0 m wide x 12.0 m long N-S avenue + twin covered brick roadside drains)
  2. `street_ew_lane_3m.usda`    (3.0 m wide x 12.0 m long E-W lane + covered brick drain & inspection slabs)
  3. `drain_soak_pit.usda`       (1.4 x 1.4 m sunken brick sedimentation soak-pit / inspection sump)
  4. `citadel_wall_battered.usda`(12.0 m long x 4.8 m base x 7.6 m high battered brick revetment wall)
  5. `citadel_bastion_tower.usda`(6.8 x 6.8 x 9.2 m projecting rectangular baked-brick bastion tower)
  6. `citadel_granary_hall.usda` (28.0 x 18.0 m ventilated 15-bay brick podium + flat-roofed timbered hall)
"""

from __future__ import annotations

import os
import sys
import bpy


def _build_street_ns_main_9m(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("StreetNS9m_Brick", mats["KilnBrick_124"])
    earth = MeshAcc("StreetNS9m_Earth", mats["MudPlaster_Alluvial"])
    bitumen = MeshAcc("StreetNS9m_Bitumen", mats["Bitumen_Seal"])
    gypsum = MeshAcc("StreetNS9m_Gypsum", mats["Gypsum_Mortar"])

    seg_l = 12.0
    # Packed alluvial carriageway (7.1 m clear cart roadway between flanking roadside brick drains)
    earth.add_box(0.0, 0.0, -0.06, 7.10, seg_l, 0.16)

    # Twin covered baked-brick roadside drains at X = -4.05 m and X = +4.05 m
    for sx in (-1.0, +1.0):
        dx = sx * 4.05
        # Drain channel floor & side walls (0.44 m internal clear width x 0.52 m deep)
        brick.add_box(dx, 0.0, -0.56, 0.96, seg_l, 0.14)
        bitumen.add_box(dx, 0.0, -0.48, 0.46, seg_l, 0.03)
        brick.add_box(dx - 0.35, 0.0, -0.22, 0.26, seg_l, 0.54)
        brick.add_box(dx + 0.35, 0.0, -0.22, 0.26, seg_l, 0.54)
        # Transverse baked-brick & gypsum removable cover slabs (with slight gaps + 1 shifted inspection slab)
        num_slabs = 16
        slab_l = seg_l / num_slabs
        for i in range(num_slabs):
            sy = -seg_l * 0.5 + (i + 0.5) * slab_l
            if i == 5 and sx < 0:
                # Offset removable inspection slab exposing the lined Harappan brick drain channel!
                gypsum.add_box(dx + 0.28, sy, +0.09, 0.86, slab_l - 0.05, 0.09)
            elif i % 4 == 0:
                gypsum.add_box(dx, sy, +0.08, 0.92, slab_l - 0.03, 0.09)
            else:
                brick.add_box(dx, sy, +0.08, 0.92, slab_l - 0.03, 0.09)

    objs = [o for o in [brick.finish(col), earth.finish(col), bitumen.finish(col), gypsum.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "street_ns_main_9m.usda"),
        max_tris_budget=1800,
        add_static_collider=False,
    )


def _build_street_ew_lane_3m(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("LaneEW3m_Brick", mats["KilnBrick_124"])
    earth = MeshAcc("LaneEW3m_Earth", mats["MudPlaster_Alluvial"])
    bitumen = MeshAcc("LaneEW3m_Bitumen", mats["Bitumen_Seal"])
    gypsum = MeshAcc("LaneEW3m_Gypsum", mats["Gypsum_Mortar"])

    seg_l = 12.0  # Aligned along X-axis (East-West) or Y-axis (instancer rotates 90 deg as needed)
    earth.add_box(-0.35, 0.0, -0.06, 2.20, seg_l, 0.16)

    # Single covered brick drain along +X side of the 3.0 m lane (X = +1.12 m)
    dx = +1.12
    brick.add_box(dx, 0.0, -0.46, 0.76, seg_l, 0.12)
    bitumen.add_box(dx, 0.0, -0.39, 0.34, seg_l, 0.03)
    brick.add_box(dx - 0.27, 0.0, -0.18, 0.22, seg_l, 0.44)
    brick.add_box(dx + 0.27, 0.0, -0.18, 0.22, seg_l, 0.44)

    num_slabs = 16
    slab_l = seg_l / num_slabs
    for i in range(num_slabs):
        sy = -seg_l * 0.5 + (i + 0.5) * slab_l
        if i % 4 == 2:
            gypsum.add_box(dx, sy, +0.07, 0.76, slab_l - 0.03, 0.08)
        else:
            brick.add_box(dx, sy, +0.07, 0.76, slab_l - 0.03, 0.08)

    objs = [o for o in [brick.finish(col), earth.finish(col), bitumen.finish(col), gypsum.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "street_ew_lane_3m.usda"),
        max_tris_budget=1500,
        add_static_collider=False,
    )


def _build_drain_soak_pit(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("SoakPit_Brick", mats["KilnBrick_124"])
    bitumen = MeshAcc("SoakPit_Bitumen", mats["Bitumen_Seal"])
    gypsum = MeshAcc("SoakPit_Gypsum", mats["Gypsum_Mortar"])

    # Square sunken brick sedimentation chamber (1.36 x 1.36 x 1.10 m)
    brick.add_box(0.0, 0.0, -0.98, 1.44, 1.44, 0.14)
    bitumen.add_box(0.0, 0.0, -0.89, 0.96, 0.96, 0.04)
    brick.add_box(-0.56, 0.0, -0.40, 0.28, 1.40, 1.02)
    brick.add_box(+0.56, 0.0, -0.40, 0.28, 1.40, 1.02)
    brick.add_box(0.0, -0.56, -0.40, 0.84, 0.28, 1.02)
    brick.add_box(0.0, +0.56, -0.40, 0.84, 0.28, 1.02)
    # Split heavy gypsum/brick removable inspection lid
    gypsum.add_box(-0.34, 0.0, +0.16, 0.66, 1.36, 0.10)
    brick.add_box(+0.36, +0.08, +0.16, 0.66, 1.36, 0.10)

    objs = [o for o in [brick.finish(col), bitumen.finish(col), gypsum.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "drain_soak_pit.usda"),
        max_tris_budget=800,
    )


def _build_citadel_wall_battered(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("CitadelWall_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("CitadelWall_Plaster", mats["MudPlaster_Alluvial"])

    # 12.0 m segment x 4.8 m base width x 7.6 m tall battered brick revetment wall
    seg_l, base_w, wall_h = 12.0, 4.8, 7.6
    brick.add_box(0.0, 0.0, wall_h * 0.5, base_w, seg_l, wall_h, batter_top=0.76)
    plaster.add_box(0.0, 0.0, wall_h + 0.08, base_w * 0.74, seg_l, 0.16)
    # Outer parapet breastwork (without medieval/palatial crenellation stereotypes — simple stepped Harappan brick coping)
    brick.add_box(-base_w * 0.34, 0.0, wall_h + 0.48, 0.48, seg_l, 0.68)
    # Periodic brick buttress pilasters along outer face
    for iy in (-4.0, 0.0, +4.0):
        brick.add_box(-base_w * 0.46, iy, wall_h * 0.46, 0.68, 1.40, wall_h * 0.92, batter_top=0.78)

    objs = [o for o in [brick.finish(col), plaster.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "citadel_wall_battered.usda"),
        max_tris_budget=1200,
    )


def _build_citadel_bastion_tower(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("CitadelBastion_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("CitadelBastion_Plaster", mats["MudPlaster_Alluvial"])

    w, h = 6.8, 9.2
    brick.add_box(0.0, 0.0, h * 0.5, w, w, h, batter_top=0.80)
    plaster.add_box(0.0, 0.0, h + 0.09, w * 0.78, w * 0.78, 0.18)
    pw = w * 0.78
    for sx, sy, bw, bl in [
        (0.0, -pw * 0.5 + 0.22, pw, 0.44),
        (0.0, +pw * 0.5 - 0.22, pw, 0.44),
        (-pw * 0.5 + 0.22, 0.0, 0.44, pw - 0.88),
        (+pw * 0.5 - 0.22, 0.0, 0.44, pw - 0.88),
    ]:
        brick.add_box(sx, sy, h + 0.48, bw, bl, 0.64)

    objs = [o for o in [brick.finish(col), plaster.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "citadel_bastion_tower.usda"),
        max_tris_budget=1000,
    )


def _build_citadel_granary_hall(mats: dict, export_usda, win_root: str) -> dict:
    """Multi-bay ventilated baked-brick podium + flat timbered superstructure (Citadel warehouse/granary)."""
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("CitadelGranary_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("CitadelGranary_Plaster", mats["MudPlaster_Alluvial"])
    timber = MeshAcc("CitadelGranary_Timber", mats["Teak_Timber"])

    # Lower battered foundation plinth (27.6 m x 17.6 m x 0.65 m)
    brick.add_box(0.0, 0.0, 0.325, 27.6, 17.6, 0.65, batter_top=0.97)

    # 5 x 3 = 15 massive ventilated baked-brick podium blocks separated by 0.85 m air-duct passages!
    pod_z0 = 0.65
    pod_h = 1.65
    block_w, block_l = 4.4, 4.6
    for ix in range(-2, 3):
        for iy in range(-1, 2):
            bx = ix * (block_w + 0.88)
            by = iy * (block_l + 0.88)
            brick.add_box(bx, by, pod_z0 + pod_h * 0.5, block_w, block_l, pod_h, batter_top=0.95)

    # Heavy Teak_Timber floor deck spanning across the ventilated podium bays + flat-roofed brick/timber hall
    deck_z = pod_z0 + pod_h + 0.14
    timber.add_box(0.0, 0.0, deck_z, 26.2, 16.2, 0.28)

    hall_h = 3.85
    hall_cz = deck_z + 0.14 + hall_h * 0.5
    # Battered brick & mud-plaster side walls with high ventilation slots + northern bullock-cart loading bay
    brick.add_box(0.0, -7.8, hall_cz, 25.8, 0.56, hall_h, batter_top=0.95)
    brick.add_box(-12.6, 0.0, hall_cz, 0.56, 15.6, hall_h, batter_top=0.95)
    brick.add_box(+12.6, 0.0, hall_cz, 0.56, 15.6, hall_h, batter_top=0.95)
    # Pillared North loading facade (+Y) for hoisting grain sacks from bullock carts
    for ix in range(-2, 3):
        brick.add_box(ix * 5.2, +7.8, hall_cz, 1.15, 0.64, hall_h, batter_top=0.95)

    # Interior grid of Teak_Timber columns + flat MudPlaster_Alluvial roof (strictly flat Harappan roof!)
    for ix in range(-2, 3):
        for iy in (-1, 0, 1):
            timber.add_box(ix * 4.8, iy * 4.4, hall_cz, 0.32, 0.32, hall_h)
    roof_z = deck_z + 0.14 + hall_h + 0.16
    plaster.add_box(0.0, 0.0, roof_z, 26.4, 16.4, 0.32)
    brick.add_box(0.0, -8.0, roof_z + 0.36, 26.4, 0.38, 0.44)
    brick.add_box(0.0, +8.0, roof_z + 0.36, 26.4, 0.38, 0.44)

    objs = [o for o in [brick.finish(col), plaster.finish(col), timber.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "citadel_granary_hall.usda"),
        max_tris_budget=4000,
    )


def build_all_infra(win_root: str) -> dict:
    tools_dir = os.path.join(win_root, "tools", "blender_ivc")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)

    import mat_library
    import export_usda

    tex_dir = os.path.join(win_root, "assets", "ivc", "textures")
    mats = mat_library.ensure_harappan_material_library(tex_dir)

    return {
        "street_ns_main_9m": _build_street_ns_main_9m(mats, export_usda, win_root),
        "street_ew_lane_3m": _build_street_ew_lane_3m(mats, export_usda, win_root),
        "drain_soak_pit": _build_drain_soak_pit(mats, export_usda, win_root),
        "citadel_wall_battered": _build_citadel_wall_battered(mats, export_usda, win_root),
        "citadel_bastion_tower": _build_citadel_bastion_tower(mats, export_usda, win_root),
        "citadel_granary_hall": _build_citadel_granary_hall(mats, export_usda, win_root),
    }
