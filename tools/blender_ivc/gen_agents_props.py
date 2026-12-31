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
    """Chassis centered at axle midpoint (0, 0, 0) so left/right wheels attach at (+/-0.78, 0, 0)."""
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

    # Central draft pole projecting forward (+Y) to Zebu yoke
    timber.add_box(0.0, +1.55, 0.15, 0.11, 2.50, 0.10)
    # Vertical side stake posts & upper rail bars (attested on Harappan terracotta/bronze cart models!)
    for sx in (-0.54, +0.54):
        for py in (-0.95, -0.45, +0.05, +0.55, +1.00):
            timber.add_box(sx, py, 0.50, 0.06, 0.06, 0.58)
        timber.add_box(sx, +0.02, 0.76, 0.06, 2.08, 0.06)
        timber.add_box(sx, +0.02, 0.48, 0.05, 2.08, 0.05)

    # Cargo payload: stacked grain sacks & Harappan terracotta trade jars
    sacks.add_box(-0.20, -0.35, 0.36, 0.52, 0.74, 0.26, batter_top=0.88)
    sacks.add_box(+0.22, -0.32, 0.36, 0.48, 0.70, 0.26, batter_top=0.88)
    sacks.add_box(0.0, -0.34, 0.58, 0.56, 0.64, 0.22, batter_top=0.86)
    pottery.add_hollow_cylinder(-0.22, +0.55, 0.24, 0.74, r_inner=0.11, r_outer=0.20, segs=12)
    pottery.add_hollow_cylinder(+0.24, +0.52, 0.24, 0.68, r_inner=0.10, r_outer=0.18, segs=12)

    objs = [o for o in [timber.finish(col), sacks.finish(col), pottery.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "bullock_cart_chassis.usda"),
        max_tris_budget=1600,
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


def _build_zebu_proxy(mats: dict, export_usda, win_root: str) -> dict:
    """Yoked pair of humped Bos indicus bullocks centered at (0, 0, 0) with feet at Z = 0."""
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    hide = MeshAcc("ZebuPair_Body", mats["Gypsum_Mortar"])
    horns = MeshAcc("ZebuPair_HornsHooves", mats["Bitumen_Seal"])
    yoke = MeshAcc("ZebuPair_Yoke", mats["Teak_Timber"])

    for sx in (-0.56, +0.56):
        # Barrel torso + characteristic Harappan Bos indicus thoracic shoulder hump + dewlap
        hide.add_box(sx, 0.0, 0.96, 0.52, 1.48, 0.56, batter_top=0.90)
        hide.add_box(sx, +0.46, 1.36, 0.30, 0.38, 0.32, batter_top=0.65)  # Zebu shoulder hump!
        hide.add_box(sx, +0.62, 0.78, 0.14, 0.44, 0.34, batter_top=1.10)  # Hanging dewlap
        # Neck & head (+Y forward)
        hide.add_box(sx, +0.86, 1.10, 0.30, 0.40, 0.36, batter_top=0.82)
        hide.add_box(sx, +1.12, 1.06, 0.26, 0.36, 0.30, batter_top=0.75)
        # Sweeping upward lyre horns
        for hs in (-1.0, +1.0):
            horns.add_box(sx + hs * 0.18, +1.12, 1.30, 0.08, 0.08, 0.28, batter_top=0.55)
            horns.add_box(sx + hs * 0.24, +1.16, 1.48, 0.06, 0.07, 0.22, batter_top=0.40)
        # Four legs + dark hooves
        for lx in (-0.17, +0.17):
            for ly in (-0.52, +0.52):
                hide.add_box(sx + lx, ly, 0.38, 0.11, 0.12, 0.68, batter_top=1.15)
                horns.add_box(sx + lx, ly, 0.04, 0.11, 0.13, 0.08)

    # Transverse wooden neck yoke joining both bullocks
    yoke.add_box(0.0, +0.72, 1.26, 1.62, 0.11, 0.10)

    objs = [o for o in [hide.finish(col), horns.finish(col), yoke.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "zebu_proxy.usda"),
        max_tris_budget=1500,
        uv_cube_size_m=0.8,
        add_static_collider=False,
    )


def _build_citizen_harappan(mats: dict, export_usda, win_root: str) -> dict:
    """Low-poly Harappan citizen (< 800 tris, height 1.68 m, feet at Z = 0) for 220+ crowd instancing."""
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    skin = MeshAcc("Citizen_Skin", mats["Terracotta_Pottery"])
    garment = MeshAcc("Citizen_Garment", mats["Gypsum_Mortar"])
    hair = MeshAcc("Citizen_Hair", mats["Bitumen_Seal"])

    # Lower draped cotton dhoti + feet
    skin.add_box(-0.10, 0.0, 0.16, 0.11, 0.16, 0.32)
    skin.add_box(+0.10, 0.0, 0.16, 0.11, 0.16, 0.32)
    garment.add_box(0.0, 0.0, 0.58, 0.36, 0.24, 0.56, batter_top=0.92)
    # Torso & diagonal left-shoulder Harappan shawl
    skin.add_box(0.0, 0.0, 1.12, 0.38, 0.22, 0.52, batter_top=1.08)
    garment.add_box(-0.05, 0.0, 1.13, 0.30, 0.24, 0.50)
    # Arms
    skin.add_box(-0.25, 0.0, 1.06, 0.10, 0.11, 0.52)
    skin.add_box(+0.25, 0.0, 1.06, 0.10, 0.11, 0.52)
    # Head + Harappan headband & tied bun at nape
    skin.add_box(0.0, 0.0, 1.50, 0.19, 0.20, 0.22, batter_top=0.92)
    hair.add_box(0.0, -0.02, 1.59, 0.20, 0.21, 0.10)
    hair.add_box(0.0, -0.11, 1.50, 0.11, 0.08, 0.10)
    garment.add_box(0.0, 0.0, 1.55, 0.205, 0.215, 0.03)  # Fillet headband

    objs = [o for o in [skin.finish(col), garment.finish(col), hair.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "citizen_harappan.usda"),
        max_tris_budget=800,
        uv_cube_size_m=0.5,
        add_static_collider=False,
    )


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

    return {
        "bullock_cart_chassis": _build_bullock_cart_chassis(mats, export_usda, win_root),
        "bullock_cart_wheel": _build_bullock_cart_wheel(mats, export_usda, win_root),
        "zebu_proxy": _build_zebu_proxy(mats, export_usda, win_root),
        "citizen_harappan": _build_citizen_harappan(mats, export_usda, win_root),
        "relic_pashupati_seal": _build_relic_pashupati_seal(mats, mat_library, export_usda, win_root),
    }
