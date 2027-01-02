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


def _add_tapered_limb(
    bm,
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    r0: float,
    r1: float,
    segs: int = 7,
) -> None:
    """Add a smooth low-poly tapered branch/trunk cylinder between 3D points p0 and p1."""
    import math
    from mathutils import Vector

    v0 = Vector(p0)
    v1 = Vector(p1)
    axis = v1 - v0
    if axis.length < 1e-4:
        return
    z_dir = axis.normalized()
    ref = Vector((0.0, 0.0, 1.0)) if abs(z_dir.z) < 0.92 else Vector((1.0, 0.0, 0.0))
    t1 = z_dir.cross(ref).normalized()
    t2 = z_dir.cross(t1).normalized()

    ring0, ring1 = [], []
    for i in range(segs):
        a = (2.0 * math.pi * i) / segs
        offset_dir = t1 * math.cos(a) + t2 * math.sin(a)
        ring0.append(bm.verts.new(tuple(v0 + offset_dir * r0)))
        ring1.append(bm.verts.new(tuple(v1 + offset_dir * r1)))
    for i in range(segs):
        ni = (i + 1) % segs
        f = bm.faces.new((ring0[i], ring0[ni], ring1[ni], ring1[i]))
        f.smooth = True


def _add_curved_leaf_card(
    bm,
    uv_layer,
    center: tuple[float, float, float],
    width: float,
    height: float,
    yaw_rad: float,
    pitch_rad: float,
    roll_rad: float = 0.0,
    arch: float = 0.16,
) -> None:
    """Add a gently arched 2x2 quad (8-tri) botanical alpha-cutout leaf-sprig card with exact [0..1] UVs."""
    import math
    from mathutils import Euler, Vector

    rot = Euler((pitch_rad, roll_rad, yaw_rad), "XYZ").to_matrix()
    ctr = Vector(center)

    # 3x3 vertex grid -> 4 smooth quads with natural downward leaf-spray droop & crown arch
    grid = []
    for iv, v in enumerate((0.0, 0.5, 1.0)):
        row = []
        for iu, u in enumerate((0.0, 0.5, 1.0)):
            lx = (u - 0.5) * width
            ly = (v - 0.5) * height
            # Gentle concave cup across width + natural drooping sprig curve along length
            lz = arch * (1.0 - 2.4 * ((u - 0.5) ** 2) - 1.6 * ((v - 0.45) ** 2))
            p = ctr + rot @ Vector((lx, ly, lz))
            row.append(bm.verts.new((p.x, p.y, p.z)))
        grid.append(row)

    uv_vals = (0.0, 0.5, 1.0)
    for iv in range(2):
        for iu in range(2):
            v00 = grid[iv][iu]
            v10 = grid[iv][iu + 1]
            v11 = grid[iv + 1][iu + 1]
            v01 = grid[iv + 1][iu]
            f = bm.faces.new((v00, v10, v11, v01))
            f.smooth = True
            coords = [
                (uv_vals[iu], uv_vals[iv]),
                (uv_vals[iu + 1], uv_vals[iv]),
                (uv_vals[iu + 1], uv_vals[iv + 1]),
                (uv_vals[iu], uv_vals[iv + 1]),
            ]
            for loop, uv in zip(f.loops, coords):
                loop[uv_layer].uv = uv


def _add_leaf_card_bouquet(
    bm,
    uv_layer,
    center: tuple[float, float, float],
    card_w: float,
    card_h: float,
    yaw_offset: float,
    cards_count: int = 4,
) -> None:
    """Create a 3D multi-angled volumetric spray of intersecting arched alpha-cutout leaf cards around a branch tip."""
    import math

    cx, cy, cz = center
    # Mix spreading horizontal canopy cards with steeper 45-68 deg angled foliage cards so trees look full at street eye-level!
    pitch_pattern = (0.34, 0.92, 0.56, 1.12, 0.74)
    for k in range(cards_count):
        ang = yaw_offset + (2.0 * math.pi * k) / cards_count
        pitch = pitch_pattern[k % len(pitch_pattern)] + 0.12 * math.sin(ang * 2.0)
        roll = 0.28 * math.cos(ang + k * 1.3)
        ox = cx + math.cos(ang) * card_w * 0.22
        oy = cy + math.sin(ang) * card_w * 0.22
        oz = cz + 0.22 * ((k % 3) - 1) * card_h * 0.55
        _add_curved_leaf_card(bm, uv_layer, (ox, oy, oz), card_w, card_h, ang, pitch, roll, arch=card_w * 0.16)


def _build_tree_leaf_cluster_harappan(mats: dict, export_usda, win_root: str) -> dict:
    """Airy 32-tri crossed alpha-cutout Harappan Pipal leaf-sprig cluster prototype for UsdGeomPointInstancer."""
    import bmesh

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("st")
    _add_leaf_card_bouquet(bm, uv_layer, (0.0, 0.0, 0.0), card_w=1.85, card_h=1.75, yaw_offset=0.35, cards_count=4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("Harappan_LeafCluster")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mats["Foliage_Pipal_Cards"])
    obj = bpy.data.objects.new("Harappan_LeafCluster", me)
    col.objects.link(obj)
    return export_usda.export_kit_usda(
        [obj],
        os.path.join(win_root, "assets", "ivc", "kits_usda", "tree_leaf_cluster_harappan.usda"),
        max_tris_budget=180,
        preserve_existing_uvs=True,
        add_static_collider=False,
    )


def _build_tree_pipal_harappan(mats: dict, export_usda, win_root: str) -> dict:
    """Realistic multi-tier branching Sacred Harappan Pipal (Ficus religiosa) with RGBA alpha-cutout leaf cards."""
    import math
    import bmesh

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    bm_bark = bmesh.new()
    # Fluted buttressed root flare & crooked gnarled Pipal trunk
    for r_ang in (0.2, 1.45, 2.75, 4.05, 5.30):
        rx, ry = math.cos(r_ang) * 0.62, math.sin(r_ang) * 0.62
        _add_tapered_limb(bm_bark, (rx, ry, -0.02), (rx * 0.25, ry * 0.25, 0.85), 0.16, 0.10, segs=5)
    _add_tapered_limb(bm_bark, (0.0, 0.0, 0.0), (0.08, -0.05, 1.45), 0.44, 0.34, segs=8)
    _add_tapered_limb(bm_bark, (0.08, -0.05, 1.40), (-0.04, 0.06, 2.75), 0.34, 0.24, segs=7)

    # 5 primary boughs splitting into 15 secondary & outer twig limbs
    boughs = [
        ((-0.02, 0.04, 2.35), ( 1.35,  0.55, 3.65), [( 2.35,  1.15, 4.55), ( 2.05, -0.25, 4.45), ( 1.55,  1.50, 4.75)]),
        ((-0.03, 0.05, 2.45), (-1.35,  0.70, 3.75), [(-2.30,  1.30, 4.60), (-2.15, -0.10, 4.50), (-1.20,  1.75, 4.85)]),
        ((-0.02, 0.02, 2.40), (-0.55, -1.45, 3.60), [(-1.25, -2.35, 4.45), ( 0.35, -2.20, 4.50), (-1.55, -1.35, 4.65)]),
        ((-0.01, 0.02, 2.50), ( 1.15, -1.15, 3.80), [( 2.05, -1.95, 4.60), ( 1.85, -0.65, 4.80), ( 0.55, -2.05, 4.70)]),
        ((-0.04, 0.06, 2.70), ( 0.12,  0.18, 4.45), [( 0.95,  0.75, 5.45), (-0.85,  0.65, 5.50), ( 0.10, -0.85, 5.40)]),
    ]
    twig_tips = []
    for p0, p1, subs in boughs:
        _add_tapered_limb(bm_bark, p0, p1, 0.19, 0.11, segs=6)
        for p2 in subs:
            _add_tapered_limb(bm_bark, p1, p2, 0.105, 0.042, segs=5)
            twig_tips.append(p2)

    bmesh.ops.recalc_face_normals(bm_bark, faces=bm_bark.faces)
    me_bark = bpy.data.meshes.new("TreePipal_Trunk")
    bm_bark.to_mesh(me_bark)
    bm_bark.free()
    me_bark.materials.append(mats["Bark_Harappan_Tree"])
    obj_bark = bpy.data.objects.new("TreePipal_Trunk", me_bark)
    col.objects.link(obj_bark)

    # Airy crossed RGBA alpha-cutout Pipal leaf-sprig cards crowning every twig tip & upper dome
    bm_leaf = bmesh.new()
    uv_layer = bm_leaf.loops.layers.uv.new("st")
    for idx, tip in enumerate(twig_tips):
        _add_leaf_card_bouquet(
            bm_leaf, uv_layer,
            (tip[0], tip[1], tip[2] + 0.25),
            card_w=1.85, card_h=1.75,
            yaw_offset=idx * 0.87,
            cards_count=3,
        )
    # Upper sunlit crown apex spray
    _add_leaf_card_bouquet(bm_leaf, uv_layer, (0.05, 0.10, 5.75), card_w=2.15, card_h=1.95, yaw_offset=0.5, cards_count=4)

    bmesh.ops.recalc_face_normals(bm_leaf, faces=bm_leaf.faces)
    me_leaf = bpy.data.meshes.new("TreePipal_Canopy")
    bm_leaf.to_mesh(me_leaf)
    bm_leaf.free()
    me_leaf.materials.append(mats["Foliage_Pipal_Cards"])
    obj_leaf = bpy.data.objects.new("TreePipal_Canopy", me_leaf)
    col.objects.link(obj_leaf)

    return export_usda.export_kit_usda(
        [obj_bark, obj_leaf],
        os.path.join(win_root, "assets", "ivc", "kits_usda", "tree_pipal_harappan.usda"),
        max_tris_budget=1400,
        uv_cube_size_m=1.1,
        add_static_collider=False,
    )


def _build_tree_neem_harappan(mats: dict, export_usda, win_root: str) -> dict:
    """Realistic branching Sindh Neem (Azadirachta indica) with feathery RGBA alpha-cutout pinnate frond cards."""
    import bmesh

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    bm_bark = bmesh.new()
    _add_tapered_limb(bm_bark, (0.0, 0.0, 0.0), (-0.05, 0.03, 1.35), 0.30, 0.23, segs=7)
    _add_tapered_limb(bm_bark, (-0.05, 0.03, 1.30), (0.03, -0.02, 2.35), 0.23, 0.16, segs=6)
    branches = [
        ((0.02, -0.01, 2.15), ( 0.95,  0.65, 3.35), [( 1.65,  1.15, 4.10), ( 1.45, -0.05, 4.05)]),
        ((0.02, -0.01, 2.20), (-1.02,  0.50, 3.45), [(-1.70,  0.95, 4.15), (-1.35, -0.45, 4.05)]),
        ((0.02, -0.02, 2.18), ( 0.15, -1.05, 3.30), [(-0.45, -1.75, 4.00), ( 0.90, -1.65, 4.05)]),
        ((0.03, -0.02, 2.30), ( 0.05,  0.10, 4.05), [( 0.65,  0.55, 4.90), (-0.60, -0.40, 4.85)]),
    ]
    twig_tips = []
    for p0, p1, subs in branches:
        _add_tapered_limb(bm_bark, p0, p1, 0.14, 0.08, segs=5)
        for p2 in subs:
            _add_tapered_limb(bm_bark, p1, p2, 0.075, 0.032, segs=5)
            twig_tips.append(p2)

    bmesh.ops.recalc_face_normals(bm_bark, faces=bm_bark.faces)
    me_bark = bpy.data.meshes.new("TreeNeem_Trunk")
    bm_bark.to_mesh(me_bark)
    bm_bark.free()
    me_bark.materials.append(mats["Bark_Harappan_Tree"])
    obj_bark = bpy.data.objects.new("TreeNeem_Trunk", me_bark)
    col.objects.link(obj_bark)

    bm_leaf = bmesh.new()
    uv_layer = bm_leaf.loops.layers.uv.new("st")
    for idx, tip in enumerate(twig_tips):
        _add_leaf_card_bouquet(
            bm_leaf, uv_layer,
            (tip[0], tip[1], tip[2] + 0.22),
            card_w=1.65, card_h=1.55,
            yaw_offset=idx * 1.13,
            cards_count=3,
        )
    _add_leaf_card_bouquet(bm_leaf, uv_layer, (0.04, 0.06, 5.10), card_w=1.80, card_h=1.65, yaw_offset=0.8, cards_count=3)

    bmesh.ops.recalc_face_normals(bm_leaf, faces=bm_leaf.faces)
    me_leaf = bpy.data.meshes.new("TreeNeem_Canopy")
    bm_leaf.to_mesh(me_leaf)
    bm_leaf.free()
    me_leaf.materials.append(mats["Foliage_Neem_Cards"])
    obj_leaf = bpy.data.objects.new("TreeNeem_Canopy", me_leaf)
    col.objects.link(obj_leaf)

    return export_usda.export_kit_usda(
        [obj_bark, obj_leaf],
        os.path.join(win_root, "assets", "ivc", "kits_usda", "tree_neem_harappan.usda"),
        max_tris_budget=1150,
        uv_cube_size_m=1.0,
        add_static_collider=False,
    )


def _add_harappan_star_oil_lamp(
    bm_clay,
    bm_oil,
    bm_flame,
    center_z: float,
    radius: float,
    spouts: int = 4,
    bowl_h: float = 0.14,
) -> None:
    """Sculpt an authentic Mature Harappan pinched-spout terracotta oil lamp (diya) + dark oil pool + wick flame."""
    import math

    segs = 20
    # Base foot, flaring pinched-spout bowl rim & interior recess
    ring_base = []
    ring_mid = []
    ring_rim_out = []
    ring_rim_in = []
    ring_in_bot = []
    for i in range(segs):
        a = (2.0 * math.pi * i) / segs
        # Pinched triangular wick spouts around rim (4-corner star diya or single-spout lug bowl!)
        pinch = (0.28 * (max(0.0, math.cos(spouts * a)) ** 3)) if spouts >= 2 else (0.34 * (max(0.0, math.cos(a)) ** 4))
        r_out = radius * (1.0 + pinch)
        r_in = max(0.02, r_out - 0.024)
        ca, sa = math.cos(a), math.sin(a)
        ring_base.append(bm_clay.verts.new((radius * 0.48 * ca, radius * 0.48 * sa, center_z)))
        ring_mid.append(bm_clay.verts.new((radius * 0.88 * ca, radius * 0.88 * sa, center_z + bowl_h * 0.48)))
        ring_rim_out.append(bm_clay.verts.new((r_out * ca, r_out * sa, center_z + bowl_h + pinch * 0.05)))
        ring_rim_in.append(bm_clay.verts.new((r_in * ca, r_in * sa, center_z + bowl_h + pinch * 0.045)))
        ring_in_bot.append(bm_clay.verts.new((radius * 0.42 * ca, radius * 0.42 * sa, center_z + bowl_h * 0.28)))

    c_bot = bm_clay.verts.new((0.0, 0.0, center_z))
    c_in = bm_clay.verts.new((0.0, 0.0, center_z + bowl_h * 0.28))
    for i in range(segs):
        ni = (i + 1) % segs
        for f in [
            bm_clay.faces.new((c_bot, ring_base[ni], ring_base[i])),
            bm_clay.faces.new((ring_base[i], ring_base[ni], ring_mid[ni], ring_mid[i])),
            bm_clay.faces.new((ring_mid[i], ring_mid[ni], ring_rim_out[ni], ring_rim_out[i])),
            bm_clay.faces.new((ring_rim_out[i], ring_rim_out[ni], ring_rim_in[ni], ring_rim_in[i])),
            bm_clay.faces.new((ring_rim_in[i], ring_rim_in[ni], ring_in_bot[ni], ring_in_bot[i])),
            bm_clay.faces.new((c_in, ring_in_bot[i], ring_in_bot[ni])),
        ]:
            f.smooth = True

    # Glossy dark sesame oil surface inside the clay dish
    oil_z = center_z + bowl_h * 0.72
    c_oil = bm_oil.verts.new((0.0, 0.0, oil_z))
    oil_ring = [bm_oil.verts.new((radius * 0.74 * math.cos(2.0 * math.pi * i / 12),
                                  radius * 0.74 * math.sin(2.0 * math.pi * i / 12), oil_z)) for i in range(12)]
    for i in range(12):
        f = bm_oil.faces.new((c_oil, oil_ring[i], oil_ring[(i + 1) % 12]))
        f.smooth = True

    # Sculpted golden teardrop flame wick(s) sitting cleanly inside the pinched spouts
    flame_coords = [(0.0, 0.0, oil_z + 0.01, 0.055, 0.16)] if spouts == 1 else [
        (radius * 0.78 * math.cos(2.0 * math.pi * k / spouts),
         radius * 0.78 * math.sin(2.0 * math.pi * k / spouts),
         oil_z + 0.015, 0.044, 0.145)
        for k in range(spouts)
    ]
    for fx, fy, fz, fr, fh in flame_coords:
        f_rings = []
        for rz_frac, r_frac in ((0.0, 0.35), (0.28, 1.0), (0.65, 0.62), (0.92, 0.18)):
            ring = [bm_flame.verts.new((
                fx + fr * r_frac * math.cos(2.0 * math.pi * i / 8),
                fy + fr * r_frac * math.sin(2.0 * math.pi * i / 8),
                fz + fh * rz_frac,
            )) for i in range(8)]
            f_rings.append(ring)
        f_tip = bm_flame.verts.new((fx, fy, fz + fh))
        for r_i in range(len(f_rings) - 1):
            for i in range(8):
                ni = (i + 1) % 8
                f = bm_flame.faces.new((f_rings[r_i][i], f_rings[r_i][ni], f_rings[r_i + 1][ni], f_rings[r_i + 1][i]))
                f.smooth = True
        for i in range(8):
            f = bm_flame.faces.new((f_rings[-1][i], f_rings[-1][(i + 1) % 8], f_tip))
            f.smooth = True


def _build_lamp_hanging_harappan(mats: dict, export_usda, win_root: str) -> dict:
    """Hanging Harappan 4-spout terracotta oil lamp suspended by 3 braided hemp cords from colonnade beams (origin at flame Z=0)."""
    import math
    import bmesh

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    bm_clay = bmesh.new()
    bm_oil = bmesh.new()
    bm_flame = bmesh.new()
    bm_cord = bmesh.new()

    # Bowl centered around Z = -0.14 .. 0.0 so placing the kit at flame world Y hangs cords cleanly up to beam Y + 1.85 m!
    _add_harappan_star_oil_lamp(bm_clay, bm_oil, bm_flame, center_z=-0.16, radius=0.22, spouts=4, bowl_h=0.14)
    # 3 braided suspension cords ascending from clay rim lugs to a wooden beam ring at Z = +1.85 m
    for k in range(3):
        a = (2.0 * math.pi * k) / 3.0 + 0.52
        rx, ry = math.cos(a) * 0.20, math.sin(a) * 0.20
        _add_tapered_limb(bm_cord, (rx, ry, -0.04), (rx * 0.14, ry * 0.14, 1.38), 0.011, 0.010, segs=5)
    _add_tapered_limb(bm_cord, (0.0, 0.0, 1.34), (0.0, 0.0, 1.88), 0.018, 0.018, segs=6)

    objs = []
    for name, bm, mat in [
        ("LampHanging_Terracotta", bm_clay, mats["Terracotta_Pottery"]),
        ("LampHanging_Oil", bm_oil, mats["Bitumen_Seal"]),
        ("LampHanging_Flame", bm_flame, mats["Harappan_Lamp_Flame"]),
        ("LampHanging_Cords", bm_cord, mats["Teak_Timber"]),
    ]:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        me.materials.append(mat)
        obj = bpy.data.objects.new(name, me)
        col.objects.link(obj)
        objs.append(obj)

    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "lamp_hanging_harappan.usda"),
        max_tris_budget=900,
        uv_cube_size_m=0.55,
        add_static_collider=False,
    )


def _build_lamp_pedestal_harappan(mats: dict, export_usda, win_root: str) -> dict:
    """Battered 1:2:4 baked-brick street/bastion plinth topped with a 4-spout Harappan terracotta lamp (base at Z=0, flame at Z=1.68 m)."""
    import bmesh
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    brick = MeshAcc("LampPedestal_Brick", mats["KilnBrick_124"])
    gypsum = MeshAcc("LampPedestal_Cap", mats["Gypsum_Mortar"])
    # Stepped baked-brick Harappan street brazier pedestal (0.68 m square base tapering to 0.48 m top, height 1.44 m)
    brick.add_beveled_box(0.0, 0.0, 0.14, 0.72, 0.72, 0.28, bevel_m=0.015)
    brick.add_box(0.0, 0.0, 0.84, 0.56, 0.56, 1.12, batter_top=0.86)
    gypsum.add_beveled_box(0.0, 0.0, 1.44, 0.58, 0.58, 0.10, bevel_m=0.015)

    bm_clay = bmesh.new()
    bm_oil = bmesh.new()
    bm_flame = bmesh.new()
    _add_harappan_star_oil_lamp(bm_clay, bm_oil, bm_flame, center_z=1.49, radius=0.26, spouts=4, bowl_h=0.17)

    objs = [o for o in [brick.finish(col), gypsum.finish(col)] if o]
    for name, bm, mat in [
        ("LampPedestal_Terracotta", bm_clay, mats["Terracotta_Pottery"]),
        ("LampPedestal_Oil", bm_oil, mats["Bitumen_Seal"]),
        ("LampPedestal_Flame", bm_flame, mats["Harappan_Lamp_Flame"]),
    ]:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        me.materials.append(mat)
        obj = bpy.data.objects.new(name, me)
        col.objects.link(obj)
        objs.append(obj)

    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "lamp_pedestal_harappan.usda"),
        max_tris_budget=1100,
        uv_cube_size_m=0.85,
        add_static_collider=False,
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
        "tree_leaf_cluster_harappan": _build_tree_leaf_cluster_harappan(mats, export_usda, win_root),
        "tree_pipal_harappan": _build_tree_pipal_harappan(mats, export_usda, win_root),
        "tree_neem_harappan": _build_tree_neem_harappan(mats, export_usda, win_root),
        "lamp_hanging_harappan": _build_lamp_hanging_harappan(mats, export_usda, win_root),
        "lamp_pedestal_harappan": _build_lamp_pedestal_harappan(mats, export_usda, win_root),
    }
