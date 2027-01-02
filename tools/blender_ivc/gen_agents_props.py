"""Dynamic Props, Bullock Cart (Split Chassis/Wheel), Citizen & Pashupati Steatite Seal Generator.

Generates 5 canonical .usda assets centered at (0, 0, 0):
  1. `bullock_cart_chassis.usda` (Harappan wooden H/A-frame ekka chassis + stake rails + grain sacks & jars)
  2. `bullock_cart_wheel.usda`   (Solid 3-plank wooden disc wheel centered at (0,0,0) around X-axis for Jolt hinge)
  3. `zebu_proxy.usda`           (Yoked pair of humped Bos indicus bullocks)
  4. `citizen_harappan.usda`     (Low-poly draped Harappan citizen for 220+ crowd instancing)
  5. `relic_pashupati_seal.usda` (3.2 x 3.2 x 0.8 cm carved steatite seal displaced & normal-baked from Shiva_Pashupati.jpg)
"""

from __future__ import annotations

import math
import os
import sys
import bpy
import bmesh
import numpy as np


def _build_bullock_cart_chassis(mats: dict, export_usda, win_root: str) -> dict:
    """Chassis centered at axle midpoint (0, 0, 0) with seated Harappan driver, goad & taut reins to the Zebu yoke."""
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    timber = MeshAcc("CartChassis_Timber", mats["Teak_Timber"])
    sacks = MeshAcc("CartChassis_GrainSacks", mats["MudPlaster_Alluvial"])
    pottery = MeshAcc("CartChassis_TradeJars", mats["Terracotta_Pottery"])

    # Wooden axle bolster block centered at (0, 0, 0), spanning X in [-0.74 .. +0.74]
    timber.add_box(0.0, 0.0, 0.04, 1.48, 0.16, 0.14)

    # Twin longitudinal Harappan chassis side beams (Y in [-1.15 .. +1.25]) + converging forward draft pole (+Y: +1.25 .. +2.75)
    for sx in (-0.52, +0.52):
        timber.add_box(sx, +0.05, 0.14, 0.11, 2.40, 0.11)
    # Transverse floor cross-slats
    for iy in range(-4, 5):
        timber.add_box(0.0, iy * 0.26, 0.21, 1.18, 0.14, 0.05)

    # Elevated front driver seat plank across the forward frame (Y = +0.86 m)
    timber.add_box(0.0, +0.86, 0.44, 1.12, 0.30, 0.06)

    # Central draft pole projecting forward (+Y) to Zebu yoke
    timber.add_box(0.0, +1.55, 0.15, 0.11, 2.50, 0.10)
    # Vertical side stake posts & upper rail bars (attested on Harappan terracotta/bronze cart models!)
    for sx in (-0.54, +0.54):
        for py in (-0.95, -0.45, +0.05, +0.55, +1.00):
            timber.add_box(sx, py, 0.50, 0.06, 0.06, 0.58)
        timber.add_box(sx, +0.02, 0.76, 0.06, 2.08, 0.06)
        timber.add_box(sx, +0.02, 0.48, 0.05, 2.08, 0.05)

    # Cargo payload shifted cleanly behind the seated driver bench
    sacks.add_box(-0.20, -0.44, 0.36, 0.52, 0.74, 0.26, batter_top=0.88)
    sacks.add_box(+0.22, -0.40, 0.36, 0.48, 0.70, 0.26, batter_top=0.88)
    sacks.add_box(0.0, -0.42, 0.58, 0.56, 0.64, 0.22, batter_top=0.86)
    pottery.add_hollow_cylinder(-0.24, +0.28, 0.24, 0.74, r_inner=0.11, r_outer=0.20, segs=12)
    pottery.add_hollow_cylinder(+0.24, +0.26, 0.24, 0.68, r_inner=0.10, r_outer=0.18, segs=12)

    # --- Seated Harappan Bullock-Cart Driver (facing +Y toward Zebu yoke, gripping reins & wooden goad!) ---
    bm_skin = bmesh.new()
    bm_dhoti = bmesh.new()
    bm_shawl = bmesh.new()
    bm_hair = bmesh.new()
    bm_reins = bmesh.new()

    # Seated hips & draped ivory cotton dhoti on front bench (Y = +0.86, Z = 0.47 .. 0.88)
    _add_lofted_tube(
        bm_dhoti,
        [
            ((0.0, +0.86, 0.47), (0.195, 0.165)),
            ((0.0, +0.88, 0.64), (0.185, 0.155)),
            ((0.0, +0.85, 0.82), (0.168, 0.130)),
        ],
        segs=10,
    )
    # Bent seated thighs (extending forward +Y) and calves/feet resting on front footboard
    for sx in (-0.11, +0.11):
        _add_lofted_curve_3d(
            bm_dhoti,
            [
                ((sx * 0.9, +0.88, 0.54), (0.088, 0.082)),
                ((sx,       +1.16, 0.52), (0.072, 0.072)),
            ],
            segs=8,
        )
        _add_lofted_curve_3d(
            bm_skin,
            [
                ((sx,       +1.16, 0.50), (0.056, 0.058)),
                ((sx * 1.05,+1.18, 0.26), (0.044, 0.048)),
                ((sx * 1.05,+1.26, 0.23), (0.048, 0.042)),
            ],
            segs=7,
        )
    # Seated upper torso leaning slightly forward toward the bullocks
    _add_lofted_tube(
        bm_skin,
        [
            ((0.0, +0.85, 0.80), (0.160, 0.118)),
            ((0.0, +0.88, 1.00), (0.178, 0.125)),
            ((0.0, +0.91, 1.16), (0.200, 0.130)),
            ((0.0, +0.92, 1.24), (0.075, 0.075)),
        ],
        segs=9,
    )
    # Terracotta-ochre draped Harappan driver shawl across left shoulder & chest
    _add_lofted_tube(
        bm_shawl,
        [
            ((-0.02, +0.86, 0.72), (0.184, 0.138)),
            ((-0.03, +0.89, 0.96), (0.194, 0.140)),
            ((-0.06, +0.91, 1.17), (0.168, 0.132)),
        ],
        segs=10,
    )
    # Forward-reaching arms holding the twin rope reins (left hand) and driving goad (right hand)
    for sx, hand_y, hand_z in ((-0.20, +1.28, 0.92), (+0.20, +1.26, 0.96)):
        _add_lofted_curve_3d(
            bm_skin,
            [
                ((sx * 1.02, +0.91, 1.14), (0.056, 0.056)),
                ((sx * 1.08, +1.08, 0.96), (0.046, 0.046)),
                ((sx * 0.82, hand_y, hand_z), (0.038, 0.040)),
            ],
            segs=7,
        )
    # Head, neck & rolled Harappan driver turban/headcloth
    _add_lofted_tube(
        bm_skin,
        [
            ((0.0, +0.92, 1.22), (0.055, 0.055)),
            ((0.0, +0.94, 1.32), (0.086, 0.095)),
            ((0.0, +0.94, 1.42), (0.094, 0.104)),
            ((0.0, +0.93, 1.50), (0.074, 0.084)),
        ],
        segs=9,
    )
    _add_lofted_tube(
        bm_shawl,
        [
            ((0.0, +0.92, 1.42), (0.108, 0.116)),
            ((0.0, +0.92, 1.49), (0.112, 0.120)),
            ((0.0, +0.91, 1.55), (0.082, 0.090)),
        ],
        segs=9,
    )
    _add_lofted_tube(
        bm_hair,
        [
            ((0.0, +1.00, 1.28), (0.045, 0.034)),
            ((0.0, +1.01, 1.34), (0.062, 0.042)),
        ],
        segs=7,
    )

    # Twin braided hemp rope reins stretching from driver's hands forward to left & right Zebu yoke/horns (+Y = +2.45 m!)
    for side_x, hand_x in ((-0.54, -0.15), (+0.54, +0.15)):
        _add_lofted_curve_3d(
            bm_reins,
            [
                ((hand_x,                  +1.27, 0.93), (0.012, 0.012)),
                ((hand_x * 0.6 + side_x * 0.4, +1.76, 0.78), (0.011, 0.011)),
                ((side_x * 0.85,           +2.28, 0.86), (0.011, 0.011)),
                ((side_x,                  +2.72, 1.12), (0.011, 0.011)),
            ],
            segs=5,
        )
    # Slender wooden driving goad rod held in driver's right hand (+X)
    _add_lofted_curve_3d(
        bm_reins,
        [
            ((+0.16, +1.10, 0.86), (0.014, 0.014)),
            ((+0.19, +1.52, 1.06), (0.012, 0.012)),
            ((+0.24, +1.98, 1.26), (0.009, 0.009)),
        ],
        segs=5,
    )

    driver_objs = []
    for suffix, bm_part, mat_part in [
        ("CartDriver_Skin", bm_skin, mats["Terracotta_Pottery"]),
        ("CartDriver_Dhoti", bm_dhoti, mats["Gypsum_Mortar"]),
        ("CartDriver_Shawl", bm_shawl, mats["Harappan_Ochre_Cloth"]),
        ("CartDriver_Hair", bm_hair, mats["Bitumen_Seal"]),
        ("CartDriver_ReinsGoad", bm_reins, mats["Teak_Timber"]),
    ]:
        bmesh.ops.recalc_face_normals(bm_part, faces=bm_part.faces)
        me_p = bpy.data.meshes.new(suffix)
        bm_part.to_mesh(me_p)
        bm_part.free()
        me_p.materials.append(mat_part)
        o_p = bpy.data.objects.new(suffix, me_p)
        col.objects.link(o_p)
        driver_objs.append(o_p)

    _apply_smooth_catmull_clark(driver_objs, levels=0)
    objs = [o for o in [timber.finish(col), sacks.finish(col), pottery.finish(col), *driver_objs] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "bullock_cart_chassis.usda"),
        max_tris_budget=3400,
        add_static_collider=False,
    )


def _build_bullock_cart_wheel(mats: dict, export_usda, win_root: str) -> dict:
    """Solid 3-plank wooden disc wheel (radius 0.52 m) centered at (0,0,0) with rotation axis = +X."""
    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    bm = bmesh.new()
    segs = 24
    radius = 0.52
    half_t = 0.045

    # Disc wheel rim & side faces around X-axis (circle in Y-Z plane!)
    ring_l, ring_r = [], []
    hub_l, hub_r = [], []
    c_l = bm.verts.new((-half_t - 0.045, 0.0, 0.0))
    c_r = bm.verts.new((+half_t + 0.045, 0.0, 0.0))
    for i in range(segs):
        a = (2.0 * math.pi * i) / segs
        cy, cz = math.cos(a), math.sin(a)
        ring_l.append(bm.verts.new((-half_t, radius * cy, radius * cz)))
        ring_r.append(bm.verts.new((+half_t, radius * cy, radius * cz)))
        hub_l.append(bm.verts.new((-half_t - 0.04, 0.14 * cy, 0.14 * cz)))
        hub_r.append(bm.verts.new((+half_t + 0.04, 0.14 * cy, 0.14 * cz)))

    for i in range(segs):
        ni = (i + 1) % segs
        bm.faces.new((ring_l[i], ring_r[i], ring_r[ni], ring_l[ni]))
        bm.faces.new((hub_r[i], ring_r[i], ring_r[ni], hub_r[ni]))
        bm.faces.new((ring_l[i], hub_l[i], hub_l[ni], ring_l[ni]))
        bm.faces.new((c_r, hub_r[i], hub_r[ni]))
        bm.faces.new((c_l, hub_l[ni], hub_l[i]))

    # Two transverse wooden batten cleats across outer face (classic 3-plank Harappan wheel construction)
    for cleat_y in (-0.22, +0.22):
        for sx in (-1.0, +1.0):
            x0 = sx * half_t
            x1 = sx * (half_t + 0.022)
            v = [
                bm.verts.new((x0, cleat_y - 0.035, -0.38)),
                bm.verts.new((x0, cleat_y + 0.035, -0.38)),
                bm.verts.new((x0, cleat_y + 0.035, +0.38)),
                bm.verts.new((x0, cleat_y - 0.035, +0.38)),
                bm.verts.new((x1, cleat_y - 0.035, -0.38)),
                bm.verts.new((x1, cleat_y + 0.035, -0.38)),
                bm.verts.new((x1, cleat_y + 0.035, +0.38)),
                bm.verts.new((x1, cleat_y - 0.035, +0.38)),
            ]
            for f in [
                (v[4], v[5], v[6], v[7]),
                (v[0], v[1], v[5], v[4]),
                (v[1], v[2], v[6], v[5]),
                (v[2], v[3], v[7], v[6]),
                (v[3], v[0], v[4], v[7]),
            ]:
                bm.faces.new(f)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("BullockCart_Wheel")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mats["Teak_Timber"])
    obj = bpy.data.objects.new("BullockCart_Wheel", me)
    col.objects.link(obj)

    return export_usda.export_kit_usda(
        [obj],
        os.path.join(win_root, "assets", "ivc", "kits_usda", "bullock_cart_wheel.usda"),
        max_tris_budget=800,
        uv_cube_size_m=0.65,
        add_static_collider=False,
    )


def _apply_smooth_catmull_clark(objs: list[bpy.types.Object], levels: int = 1) -> None:
    """Apply Catmull-Clark organic subdivision and smooth vertex normals to eliminate blocky silhouettes."""
    if bpy.context.active_object and bpy.context.active_object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    for obj in objs:
        if obj is None or obj.type != "MESH":
            continue
        if levels > 0:
            mod = obj.modifiers.new(name="SmoothSubd", type="SUBSURF")
            mod.subdivision_type = "CATMULL_CLARK"
            mod.levels = levels
            mod.render_levels = levels
            bpy.ops.object.select_all(action="DESELECT")
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.modifier_apply(modifier=mod.name)
        for poly in obj.data.polygons:
            poly.use_smooth = True


def _add_lofted_tube(
    bm: bmesh.types.BMesh,
    sections: list[tuple[tuple[float, float, float], tuple[float, float]]],
    segs: int = 10,
    cap_bottom: bool = True,
    cap_top: bool = True,
) -> None:
    """Build a smooth anatomical/draped lofted elliptical tube along [(center_xyz, (rx, ry)), ...]."""
    rings = []
    for (cx, cy, cz), (rx, ry) in sections:
        ring = []
        for i in range(segs):
            a = (2.0 * math.pi * i) / segs
            ring.append(bm.verts.new((cx + rx * math.cos(a), cy + ry * math.sin(a), cz)))
        rings.append(ring)

    for r_idx in range(len(rings) - 1):
        r0 = rings[r_idx]
        r1 = rings[r_idx + 1]
        for i in range(segs):
            ni = (i + 1) % segs
            f = bm.faces.new((r0[i], r0[ni], r1[ni], r1[i]))
            f.smooth = True

    if cap_bottom and rings:
        cb = bm.verts.new(sections[0][0])
        for i in range(segs):
            ni = (i + 1) % segs
            f = bm.faces.new((cb, rings[0][ni], rings[0][i]))
            f.smooth = True
    if cap_top and rings:
        ct = bm.verts.new(sections[-1][0])
        for i in range(segs):
            ni = (i + 1) % segs
            f = bm.faces.new((ct, rings[-1][i], rings[-1][ni]))
            f.smooth = True


def _add_lofted_curve_3d(
    bm: bmesh.types.BMesh,
    spine_pts_and_radii: list[tuple[tuple[float, float, float], tuple[float, float]]],
    segs: int = 10,
) -> None:
    """Loft a smooth 3D anatomical tube along an arbitrary 3D spine [(pt_xyz, (r_horiz, r_vert)), ...]."""
    from mathutils import Vector

    rings = []
    n_pts = len(spine_pts_and_radii)
    for idx, (pt, (rh, rv)) in enumerate(spine_pts_and_radii):
        p_cur = Vector(pt)
        p_prev = Vector(spine_pts_and_radii[max(0, idx - 1)][0])
        p_next = Vector(spine_pts_and_radii[min(n_pts - 1, idx + 1)][0])
        tangent = p_next - p_prev
        if tangent.length < 1e-5:
            tangent = Vector((0.0, 1.0, 0.0))
        else:
            tangent.normalize()
        up_ref = Vector((0.0, 0.0, 1.0)) if abs(tangent.z) < 0.92 else Vector((0.0, 1.0, 0.0))
        side = tangent.cross(up_ref).normalized()
        up_ortho = side.cross(tangent).normalized()

        ring = []
        for i in range(segs):
            a = (2.0 * math.pi * i) / segs
            pos = p_cur + side * (rh * math.cos(a)) + up_ortho * (rv * math.sin(a))
            ring.append(bm.verts.new((pos.x, pos.y, pos.z)))
        rings.append(ring)

    for r_idx in range(len(rings) - 1):
        r0, r1 = rings[r_idx], rings[r_idx + 1]
        for i in range(segs):
            ni = (i + 1) % segs
            f = bm.faces.new((r0[i], r0[ni], r1[ni], r1[i]))
            f.smooth = True

    if rings:
        c0 = bm.verts.new(spine_pts_and_radii[0][0])
        c1 = bm.verts.new(spine_pts_and_radii[-1][0])
        for i in range(segs):
            ni = (i + 1) % segs
            f0 = bm.faces.new((c0, rings[0][ni], rings[0][i]))
            f1 = bm.faces.new((c1, rings[-1][i], rings[-1][ni]))
            f0.smooth = True
            f1.smooth = True


def _build_zebu_proxy(mats: dict, export_usda, win_root: str) -> dict:
    """Seamless sculpted yoked pair of humped Bos indicus bullocks centered at (0, 0, 0) with feet at Z = 0."""
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    bm_hide = bmesh.new()
    bm_horns = bmesh.new()
    yoke = MeshAcc("ZebuPair_Yoke", mats["Teak_Timber"])

    for sx in (-0.56, +0.56):
        # 1. Continuous lofted Bos indicus rump -> barrel ribcage -> chest -> neck -> skull -> tapered muzzle (+Y)
        _add_lofted_curve_3d(
            bm_hide,
            [
                ((sx, -0.76, 0.96), (0.16, 0.18)),
                ((sx, -0.52, 1.00), (0.25, 0.27)),
                ((sx,  0.00, 0.98), (0.28, 0.30)),
                ((sx, +0.48, 1.00), (0.26, 0.31)),
                ((sx, +0.82, 1.10), (0.17, 0.22)),
                ((sx, +1.08, 1.12), (0.14, 0.17)),
                ((sx, +1.28, 1.01), (0.10, 0.11)),
                ((sx, +1.39, 0.95), (0.075, 0.08)),
            ],
            segs=10,
        )
        # 2. Prominent sculpted Harappan Zebu thoracic hump & hanging throat dewlap
        _add_lofted_tube(
            bm_hide,
            [
                ((sx, +0.44, 1.16), (0.19, 0.24)),
                ((sx, +0.46, 1.38), (0.16, 0.21)),
                ((sx, +0.45, 1.52), (0.10, 0.14)),
            ],
            segs=10,
        )
        _add_lofted_curve_3d(
            bm_hide,
            [
                ((sx, +0.50, 0.84), (0.06, 0.15)),
                ((sx, +0.76, 0.74), (0.055, 0.17)),
                ((sx, +1.02, 0.88), (0.045, 0.12)),
            ],
            segs=8,
        )
        # 3. Seamless sweeping curved lyre horns
        for hs in (-1.0, +1.0):
            _add_lofted_curve_3d(
                bm_horns,
                [
                    ((sx + hs * 0.10, +1.07, 1.18), (0.042, 0.042)),
                    ((sx + hs * 0.20, +1.10, 1.34), (0.034, 0.034)),
                    ((sx + hs * 0.26, +1.14, 1.51), (0.024, 0.024)),
                    ((sx + hs * 0.21, +1.18, 1.66), (0.012, 0.012)),
                ],
                segs=7,
            )
        # 4. Canonical symmetric rest-pose jointed legs + dark cloven hooves (ready for GPU quadruped gait skinning!)
        for lx in (-0.165, +0.165):
            for ly in (-0.52, +0.50):
                _add_lofted_tube(
                    bm_hide,
                    [
                        ((sx + lx * 0.92, ly, 0.86), (0.088, 0.102)),
                        ((sx + lx * 0.98, ly, 0.64), (0.068, 0.076)),
                        ((sx + lx,        ly, 0.45), (0.056, 0.062)),
                        ((sx + lx,        ly, 0.25), (0.048, 0.054)),
                        ((sx + lx,        ly, 0.08), (0.044, 0.050)),
                    ],
                    segs=8,
                )
                _add_lofted_tube(
                    bm_horns,
                    [
                        ((sx + lx, ly + 0.01, 0.00), (0.052, 0.062)),
                        ((sx + lx, ly,        0.09), (0.046, 0.052)),
                    ],
                    segs=8,
                )

    bmesh.ops.recalc_face_normals(bm_hide, faces=bm_hide.faces)
    me_hide = bpy.data.meshes.new("ZebuPair_Body")
    bm_hide.to_mesh(me_hide)
    bm_hide.free()
    me_hide.materials.append(mats["Gypsum_Mortar"])
    obj_hide = bpy.data.objects.new("ZebuPair_Body", me_hide)
    col.objects.link(obj_hide)

    bmesh.ops.recalc_face_normals(bm_horns, faces=bm_horns.faces)
    me_horns = bpy.data.meshes.new("ZebuPair_HornsHooves")
    bm_horns.to_mesh(me_horns)
    bm_horns.free()
    me_horns.materials.append(mats["Bitumen_Seal"])
    obj_horns = bpy.data.objects.new("ZebuPair_HornsHooves", me_horns)
    col.objects.link(obj_horns)

    yoke.add_beveled_box(0.0, +0.72, 1.27, 1.66, 0.12, 0.10, bevel_m=0.018)
    obj_yoke = yoke.finish(col)

    objs = [o for o in [obj_hide, obj_horns, obj_yoke] if o]
    _apply_smooth_catmull_clark(objs, levels=0)
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "zebu_proxy.usda"),
        max_tris_budget=2800,
        uv_cube_size_m=0.8,
        add_static_collider=False,
    )


def _build_draped_harappan_humanoid(
    archetype_key: str,
    usda_filename: str,
    primary_cloth_mat,
    secondary_cloth_mat,
    skin_mat,
    hair_mat,
    export_usda,
    win_root: str,
    has_priest_shawl: bool = False,
    has_turban: bool = False,
    has_shoulder_pot: bool = False,
    pottery_mat=None,
) -> dict:
    """Build a smooth, proportioned, organically draped Harappan citizen (~1,350-1,850 tris, feet at Z=0)."""
    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    bm_skin = bmesh.new()
    bm_cloth1 = bmesh.new()
    bm_cloth2 = bmesh.new()
    bm_hair = bmesh.new()

    # 1. Canonical symmetric A-pose jointed legs (ankles Z=0.08, knees Z=0.48, hips Z=0.88) for smooth GPU LBS walk/jog!
    for sx in (-0.098, +0.098):
        _add_lofted_tube(
            bm_skin,
            [
                ((sx, +0.035, 0.00), (0.050, 0.095)),
                ((sx, +0.008, 0.08), (0.045, 0.060)),
                ((sx,  0.000, 0.28), (0.056, 0.060)),
                ((sx,  0.000, 0.48), (0.062, 0.066)),
                ((sx,  0.000, 0.68), (0.072, 0.076)),
                ((sx,  0.000, 0.86), (0.078, 0.082)),
            ],
            segs=8,
        )

    # 2. Multi-ring pleated Harappan lower cotton dhoti / lungi wrap (Z: 0.36 .. 0.96 m -> flexes smoothly with thigh stride!)
    _add_lofted_tube(
        bm_cloth2,
        [
            ((0.0, 0.00, 0.36), (0.184, 0.140)),
            ((0.0, 0.00, 0.48), (0.192, 0.146)),
            ((0.0, 0.00, 0.62), (0.190, 0.144)),
            ((0.0, 0.00, 0.76), (0.180, 0.136)),
            ((0.0, 0.00, 0.88), (0.172, 0.128)),
            ((0.0, 0.00, 0.96), (0.166, 0.124)),
        ],
        segs=12,
    )

    # 3. Proportioned upper torso, shoulders & neck (Z: 0.94 .. 1.44 m)
    if has_turban:
        # Merchant full-draped ochre tunic upper body + rolled waist sash
        _add_lofted_tube(
            bm_cloth1,
            [
                ((0.0, 0.0, 0.88), (0.182, 0.138)),
                ((0.0, 0.0, 1.08), (0.190, 0.132)),
                ((0.0, 0.0, 1.30), (0.215, 0.138)),
                ((0.0, 0.0, 1.38), (0.145, 0.105)),
            ],
            segs=12,
        )
    else:
        _add_lofted_tube(
            bm_skin,
            [
                ((0.0, 0.0, 0.94), (0.162, 0.118)),
                ((0.0, 0.0, 1.14), (0.178, 0.124)),
                ((0.0, 0.0, 1.31), (0.205, 0.130)),
                ((0.0, 0.0, 1.38), (0.075, 0.075)),
            ],
            segs=10,
        )

    if has_priest_shawl:
        # Iconic Mohenjo-daro Priest-King left-shoulder madder-red trefoil shawl draped diagonally across chest!
        _add_lofted_tube(
            bm_cloth1,
            [
                ((-0.03, 0.0, 0.72), (0.192, 0.148)),
                ((-0.04, 0.0, 0.98), (0.198, 0.145)),
                ((-0.05, 0.0, 1.20), (0.205, 0.144)),
                ((-0.09, 0.0, 1.35), (0.145, 0.130)),
            ],
            segs=12,
        )
    elif not has_turban:
        # Artisan diagonal cotton waist sash & chest cord
        _add_lofted_tube(
            bm_cloth1,
            [
                ((0.0, 0.0, 0.88), (0.184, 0.140)),
                ((0.0, 0.0, 0.99), (0.180, 0.136)),
            ],
            segs=12,
        )

    # 4. Canonical symmetric A-pose jointed arms (shoulders Z=1.30, elbows Z=1.09, wrists Z=0.88, cleanly cleared at |X|>=0.215!)
    for sx in (-0.238, +0.238):
        top_mat_bm = bm_cloth1 if (has_turban or (has_priest_shawl and sx < 0)) else bm_skin
        _add_lofted_tube(
            top_mat_bm,
            [
                ((sx * 0.90, 0.0, 1.31), (0.060, 0.060)),
                ((sx * 0.98, 0.0, 1.20), (0.054, 0.054)),
                ((sx * 1.02, 0.0, 1.09), (0.048, 0.050)),
            ],
            segs=8,
        )
        _add_lofted_tube(
            bm_skin,
            [
                ((sx * 1.02, 0.0, 1.10), (0.047, 0.049)),
                ((sx * 1.04, 0.0, 0.98), (0.042, 0.044)),
                ((sx * 1.05, 0.0, 0.88), (0.038, 0.042)),
                ((sx * 1.05, 0.01, 0.79), (0.034, 0.046)),
            ],
            segs=8,
        )

    # 5. Sculpted head, neck, Harappan hair bun / beard / rolled merchant turban & fillet headband
    _add_lofted_tube(
        bm_skin,
        [
            ((0.0, 0.00, 1.36), (0.058, 0.058)),
            ((0.0, 0.01, 1.45), (0.088, 0.098)),
            ((0.0, 0.01, 1.55), (0.096, 0.106)),
            ((0.0, 0.00, 1.64), (0.078, 0.088)),
        ],
        segs=10,
    )

    if has_turban:
        _add_lofted_tube(
            bm_cloth1,
            [
                ((0.0, -0.01, 1.56), (0.112, 0.120)),
                ((0.0, -0.01, 1.63), (0.118, 0.126)),
                ((0.0, -0.02, 1.69), (0.086, 0.095)),
            ],
            segs=10,
        )
    else:
        # Classic Harappan parted hair cap + tied bun at nape + fillet headband (Priest-King style)
        _add_lofted_tube(
            bm_hair,
            [
                ((0.0, -0.015, 1.55), (0.100, 0.110)),
                ((0.0, -0.020, 1.62), (0.098, 0.108)),
                ((0.0, -0.020, 1.67), (0.068, 0.076)),
            ],
            segs=10,
        )
        _add_lofted_tube(
            bm_hair,
            [
                ((0.0, -0.115, 1.49), (0.052, 0.045)),
                ((0.0, -0.130, 1.53), (0.056, 0.050)),
                ((0.0, -0.115, 1.57), (0.042, 0.038)),
            ],
            segs=8,
        )
        if has_priest_shawl:
            # Trimmed Priest-King beard & white fillet headband
            _add_lofted_tube(
                bm_hair,
                [
                    ((0.0, +0.065, 1.41), (0.048, 0.036)),
                    ((0.0, +0.072, 1.47), (0.066, 0.046)),
                ],
                segs=8,
            )
            _add_lofted_tube(
                bm_cloth2,
                [
                    ((0.0, -0.01, 1.575), (0.104, 0.113)),
                    ((0.0, -0.01, 1.600), (0.104, 0.113)),
                ],
                segs=10,
                cap_bottom=False,
                cap_top=False,
            )

    objs = []
    for name_suffix, bm_part, mat_part in [
        ("Skin", bm_skin, skin_mat),
        ("PrimaryCloth", bm_cloth1, primary_cloth_mat),
        ("SecondaryCloth", bm_cloth2, secondary_cloth_mat),
        ("Hair", bm_hair, hair_mat),
    ]:
        if len(bm_part.faces) == 0:
            bm_part.free()
            continue
        bmesh.ops.recalc_face_normals(bm_part, faces=bm_part.faces)
        me = bpy.data.meshes.new(f"{archetype_key}_{name_suffix}")
        bm_part.to_mesh(me)
        bm_part.free()
        me.materials.append(mat_part)
        obj = bpy.data.objects.new(f"{archetype_key}_{name_suffix}", me)
        col.objects.link(obj)
        objs.append(obj)

    if has_shoulder_pot and pottery_mat is not None:
        bm_pot = bmesh.new()
        _add_lofted_tube(
            bm_pot,
            [
                ((+0.20, +0.10, 0.94), (0.06, 0.06)),
                ((+0.20, +0.10, 1.04), (0.12, 0.12)),
                ((+0.20, +0.10, 1.14), (0.09, 0.09)),
                ((+0.20, +0.10, 1.19), (0.10, 0.10)),
            ],
            segs=10,
        )
        bmesh.ops.recalc_face_normals(bm_pot, faces=bm_pot.faces)
        me_pot = bpy.data.meshes.new(f"{archetype_key}_Vessel")
        bm_pot.to_mesh(me_pot)
        bm_pot.free()
        me_pot.materials.append(pottery_mat)
        obj_pot = bpy.data.objects.new(f"{archetype_key}_Vessel", me_pot)
        col.objects.link(obj_pot)
        objs.append(obj_pot)

    _apply_smooth_catmull_clark(objs, levels=0)
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", usda_filename),
        max_tris_budget=2600,
        uv_cube_size_m=0.55,
        add_static_collider=False,
    )


def _build_all_citizens(mats: dict, export_usda, win_root: str) -> dict:
    """Export 3 smooth draped Harappan citizen archetypes + canonical citizen_harappan.usda."""
    import shutil

    priest = _build_draped_harappan_humanoid(
        "CitizenPriest",
        "citizen_priest_elder.usda",
        primary_cloth_mat=mats["Harappan_Madder_Cloth"],
        secondary_cloth_mat=mats["Gypsum_Mortar"],
        skin_mat=mats["Terracotta_Pottery"],
        hair_mat=mats["Bitumen_Seal"],
        export_usda=export_usda,
        win_root=win_root,
        has_priest_shawl=True,
    )
    merchant = _build_draped_harappan_humanoid(
        "CitizenMerchant",
        "citizen_merchant.usda",
        primary_cloth_mat=mats["Harappan_Ochre_Cloth"],
        secondary_cloth_mat=mats["Gypsum_Mortar"],
        skin_mat=mats["Terracotta_Pottery"],
        hair_mat=mats["Bitumen_Seal"],
        export_usda=export_usda,
        win_root=win_root,
        has_turban=True,
    )
    artisan = _build_draped_harappan_humanoid(
        "CitizenArtisan",
        "citizen_artisan.usda",
        primary_cloth_mat=mats["Harappan_Madder_Cloth"],
        secondary_cloth_mat=mats["MudPlaster_Alluvial"],
        skin_mat=mats["Terracotta_Pottery"],
        hair_mat=mats["Bitumen_Seal"],
        export_usda=export_usda,
        win_root=win_root,
        has_shoulder_pot=True,
        pottery_mat=mats["Terracotta_Pottery"],
    )
    # Keep canonical citizen_harappan.usda updated to the smooth draped Priest-Elder archetype
    kits_dir = os.path.join(win_root, "assets", "ivc", "kits_usda")
    shutil.copyfile(
        os.path.join(kits_dir, "citizen_priest_elder.usda"),
        os.path.join(kits_dir, "citizen_harappan.usda"),
    )
    return {
        "citizen_priest_elder": priest,
        "citizen_merchant": merchant,
        "citizen_artisan": artisan,
    }


def _smooth_box_blur_2d(arr: np.ndarray, passes: int = 2) -> np.ndarray:
    out = arr.astype(np.float32)
    for _ in range(passes):
        out = (
            out * 4.0
            + np.roll(out, 1, axis=0)
            + np.roll(out, -1, axis=0)
            + np.roll(out, 1, axis=1)
            + np.roll(out, -1, axis=1)
        ) / 8.0
    return out


def _build_relic_pashupati_seal(mats: dict, mat_library, export_usda, win_root: str) -> dict:
    """Build 3.2 cm x 3.2 cm x 0.8 cm carved steatite Pashupati Seal (~2,180 tris) with baked 1024x1024 normal & albedo maps."""
    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection

    ref_img_path = os.path.join(win_root, "assets", "ivc", "refs", "Shiva_Pashupati.jpg")
    tex_dir = os.path.join(win_root, "assets", "ivc", "textures")
    bake_res = 512

    if os.path.exists(ref_img_path):
        src_img = bpy.data.images.load(ref_img_path, check_existing=True)
        src_img.scale(bake_res, bake_res)
        raw = np.empty(bake_res * bake_res * 4, dtype=np.float32)
        src_img.pixels.foreach_get(raw)
        rgba_src = raw.reshape((bake_res, bake_res, 4))
        lum = 0.299 * rgba_src[..., 0] + 0.587 * rgba_src[..., 1] + 0.114 * rgba_src[..., 2]
        # Enhance local relief contrast + smooth micro-JPEG noise
        lum_smooth = _smooth_box_blur_2d(lum, passes=2)
        lum_broad = _smooth_box_blur_2d(lum, passes=12)
        relief = np.clip(0.55 * lum_smooth + 0.85 * (lum_smooth - lum_broad) + 0.22, 0.0, 1.0)
        # Preserve the authentic diagonal lower-right antique fracture bevel from the excavated seal!
        used_reference = True
    else:
        # Procedural horned yogic figure & script fallback
        yy, xx = np.meshgrid(np.linspace(-1, 1, bake_res), np.linspace(-1, 1, bake_res), indexing="ij")
        horns = np.exp(-((np.sqrt((xx) ** 2 + (yy - 0.25) ** 2) - 0.35) ** 2) / 0.004) * (yy > 0.2)
        torso = np.exp(-(xx ** 2 / 0.03 + (yy + 0.1) ** 2 / 0.08))
        relief = np.clip(0.35 + 0.45 * (horns + torso), 0.0, 1.0).astype(np.float32)
        rgba_src = None
        used_reference = False

    # Taper border margin cleanly into beveled steatite rim
    edge_ramp = np.minimum(
        np.minimum(np.linspace(0, 1, bake_res)[None, :], np.linspace(1, 0, bake_res)[None, :]),
        np.minimum(np.linspace(0, 1, bake_res)[:, None], np.linspace(1, 0, bake_res)[:, None]),
    )
    rim_mask = np.clip(edge_ramp * 24.0, 0.0, 1.0).astype(np.float32)
    height_map = (relief * rim_mask + 0.42 * (1.0 - rim_mask)).astype(np.float32)

    # Bake 512x512 tangent-space normal map, cavity-shaded fired steatite albedo, and polished/carved roughness
    normal_rgba = mat_library._height_to_normal_rgba(height_map, strength=5.2)
    if rgba_src is not None:
        # Blend authentic photograph chromaticity with fired creamy-ochre steatite tone
        steatite_tint = np.array([0.76, 0.61, 0.40], dtype=np.float32)
        albedo_rgb = np.clip(0.58 * rgba_src[..., :3] + 0.42 * steatite_tint * (0.55 + 0.65 * height_map[..., None]), 0.03, 0.96)
    else:
        albedo_rgb = np.stack([0.74 * height_map, 0.60 * height_map, 0.40 * height_map], axis=-1)

    albedo_rgba = np.concatenate([albedo_rgb.astype(np.float32), np.ones((bake_res, bake_res, 1), dtype=np.float32)], axis=-1)
    rough_val = np.clip(0.64 - 0.30 * height_map, 0.24, 0.82).astype(np.float32)
    rough_rgba = np.stack([rough_val, rough_val, rough_val, np.ones_like(rough_val)], axis=-1)

    seal_maps = {
        "albedo": mat_library._save_rgba_float_image(
            "IVC_Pashupati_Albedo", albedo_rgba, os.path.join(tex_dir, "pashupati_seal_albedo.png"), is_data=False
        ),
        "normal": mat_library._save_rgba_float_image(
            "IVC_Pashupati_Normal", normal_rgba, os.path.join(tex_dir, "pashupati_seal_normal.png"), is_data=True
        ),
        "roughness": mat_library._save_rgba_float_image(
            "IVC_Pashupati_Rough", rough_rgba, os.path.join(tex_dir, "pashupati_seal_roughness.png"), is_data=True
        ),
    }
    seal_mat = mat_library._build_principled_material("Steatite_Pashupati_Seal", seal_maps, roughness=0.36, ior=1.56)

    # Construct 3.2 cm x 3.2 cm x 0.8 cm steatite slab mesh (~2,180 triangles) with displaced relief front face!
    # Slab lies flat on Z = 0..0.008 m with carved face pointing UP (+Z in Blender -> +Y or tilted on plinth in city)
    w_m = 0.032
    h_m = 0.032
    thick_m = 0.008
    disp_amp_m = 0.00095  # ~0.95 mm physical relief + normal map micro-detail
    n_grid = 31  # 31 x 31 quads = 961 quads = 1,922 front triangles (+ sides/back ~2,060 tris total!)

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("st")

    top_verts = []
    for iy in range(n_grid + 1):
        v_coord = iy / n_grid
        py = (v_coord - 0.5) * h_m
        px_row_idx = min(int(v_coord * (bake_res - 1)), bake_res - 1)
        row = []
        for ix in range(n_grid + 1):
            u_coord = ix / n_grid
            px = (u_coord - 0.5) * w_m
            px_col_idx = min(int(u_coord * (bake_res - 1)), bake_res - 1)
            dz = (float(height_map[px_row_idx, px_col_idx]) - 0.5) * disp_amp_m
            vert = bm.verts.new((px, py, thick_m + dz))
            row.append((vert, u_coord, v_coord))
        top_verts.append(row)

    for iy in range(n_grid):
        for ix in range(n_grid):
            v00, u00, t00 = top_verts[iy][ix]
            v10, u10, t10 = top_verts[iy][ix + 1]
            v11, u11, t11 = top_verts[iy + 1][ix + 1]
            v01, u01, t01 = top_verts[iy + 1][ix]
            f = bm.faces.new((v00, v10, v11, v01))
            f.smooth = True
            for loop, (uc, vc) in zip(f.loops, [(u00, t00), (u10, t10), (u11, t11), (u01, t01)]):
                loop[uv_layer].uv = (uc, vc)

    # Bottom rim perimeter & reverse perforated steatite suspension boss (Z = 0.0)
    bot_ring_s = [bm.verts.new((top_verts[0][ix][0].co.x, -h_m * 0.5, 0.0)) for ix in range(n_grid + 1)]
    bot_ring_n = [bm.verts.new((top_verts[n_grid][ix][0].co.x, +h_m * 0.5, 0.0)) for ix in range(n_grid + 1)]
    bot_ring_w = [bm.verts.new((-w_m * 0.5, top_verts[iy][0][0].co.y, 0.0)) for iy in range(n_grid + 1)]
    bot_ring_e = [bm.verts.new((+w_m * 0.5, top_verts[iy][n_grid][0].co.y, 0.0)) for iy in range(n_grid + 1)]

    def _assign_border_uv(face):
        for lp in face.loops:
            lp[uv_layer].uv = (0.04, 0.04)

    for ix in range(n_grid):
        _assign_border_uv(bm.faces.new((bot_ring_s[ix], bot_ring_s[ix + 1], top_verts[0][ix + 1][0], top_verts[0][ix][0])))
        _assign_border_uv(bm.faces.new((top_verts[n_grid][ix][0], top_verts[n_grid][ix + 1][0], bot_ring_n[ix + 1], bot_ring_n[ix])))
    for iy in range(n_grid):
        _assign_border_uv(bm.faces.new((top_verts[iy][0][0], top_verts[iy + 1][0][0], bot_ring_w[iy + 1], bot_ring_w[iy])))
        _assign_border_uv(bm.faces.new((bot_ring_e[iy], bot_ring_e[iy + 1], top_verts[iy + 1][n_grid][0], top_verts[iy][n_grid][0])))

    # Bottom cap
    c00 = bot_ring_s[0]
    c10 = bot_ring_s[n_grid]
    c11 = bot_ring_n[n_grid]
    c01 = bot_ring_n[0]
    _assign_border_uv(bm.faces.new((c00, c01, c11, c10)))

    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("Relic_Pashupati_Seal")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(seal_mat)
    obj = bpy.data.objects.new("Relic_Pashupati_Seal", me)
    col.objects.link(obj)

    info = export_usda.export_kit_usda(
        [obj],
        os.path.join(win_root, "assets", "ivc", "kits_usda", "relic_pashupati_seal.usda"),
        max_tris_budget=2600,
        preserve_existing_uvs=True,
        add_static_collider=False,
    )
    info["used_shiva_pashupati_jpg"] = used_reference
    export_usda.frame_viewport_on_objects([obj], azimuth_deg=-18.0, elevation_deg=62.0, distance_scale=2.2)
    return info


def build_all_agents_and_props(win_root: str) -> dict:
    tools_dir = os.path.join(win_root, "tools", "blender_ivc")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)

    import mat_library
    import export_usda

    tex_dir = os.path.join(win_root, "assets", "ivc", "textures")
    mats = mat_library.ensure_harappan_material_library(tex_dir)

    citizens_info = _build_all_citizens(mats, export_usda, win_root)
    return {
        "bullock_cart_chassis": _build_bullock_cart_chassis(mats, export_usda, win_root),
        "bullock_cart_wheel": _build_bullock_cart_wheel(mats, export_usda, win_root),
        "zebu_proxy": _build_zebu_proxy(mats, export_usda, win_root),
        **citizens_info,
        "relic_pashupati_seal": _build_relic_pashupati_seal(mats, mat_library, export_usda, win_root),
    }
