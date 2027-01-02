"""Mature Harappan (c. 2500 BCE) PBR & UsdPreviewSurface Material Library for Blender 5.3+.

Generates seamless 1024x1024 PBR texture maps (albedo, tangent-space normal, roughness)
into `assets/ivc/textures/` and builds USDPreviewSurface-ready Principled BSDF materials:
  - KilnBrick_124       (1:2:4 baked brick bond ~7x14x28 cm + recessed gypsum/mud mortar)
  - MudPlaster_Alluvial (Sindh alluvial buff silt-and-chaff exterior/courtyard plaster)
  - Bitumen_Seal        (Waterproofing mastic bitumen layer in Great Bath tank)
  - Gypsum_Mortar       (Finely dressed pale buff gypsum paving & coping)
  - Teak_Timber         (Flat roof beams, door lintels, bullock-cart chassis & plank wheels)
  - Terracotta_Pottery  (Wheel-thrown red-slip Harappan storage jars & drain chutes)
  - Steatite_Carved     (Fired alkali-glazed creamy-ochre steatite seal stone)
  - GreatBath_Water     (Transmissive IOR 1.333 shallow mineral-silt basin water)
"""

from __future__ import annotations

import os
import bpy
import numpy as np


def _save_rgba_float_image(name: str, rgba: np.ndarray, out_path: str, is_data: bool) -> bpy.types.Image:
    """Create or refresh a Blender Image datablock and write PNG to `out_path`."""
    h, w, _ = rgba.shape
    os.makedirs(os.path.dirname(out_path), exist_ok=True)

    if name in bpy.data.images:
        bpy.data.images.remove(bpy.data.images[name])

    img = bpy.data.images.new(name=name, width=w, height=h, alpha=False, float_buffer=False)
    # Blender image.pixels is bottom-to-top flat RGBA float32
    flat = np.clip(rgba, 0.0, 1.0).astype(np.float32).ravel()
    img.pixels.foreach_set(flat)
    img.filepath_raw = out_path
    img.file_format = "PNG"
    img.save()
    img.colorspace_settings.name = "Non-Color" if is_data else "sRGB"
    return img


def _height_to_normal_rgba(height: np.ndarray, strength: float = 2.5) -> np.ndarray:
    """Convert periodic [H, W] heightmap in [0..1] to OpenGL tangent-space normal RGBA."""
    dh_dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5 * strength
    dh_dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5 * strength
    nx = -dh_dx
    ny = -dh_dy
    nz = np.ones_like(height)
    inv_len = 1.0 / np.maximum(np.sqrt(nx * nx + ny * ny + nz * nz), 1e-6)
    rgb = np.stack([nx * inv_len * 0.5 + 0.5, ny * inv_len * 0.5 + 0.5, nz * inv_len * 0.5 + 0.5], axis=-1)
    alpha = np.ones((*height.shape, 1), dtype=np.float32)
    return np.concatenate([rgb, alpha], axis=-1)


def _tileable_fbm(size: int, seed: int, octaves: tuple[int, ...] = (4, 8, 16, 32, 64)) -> np.ndarray:
    """Fast periodic Fourier-domain FBM noise in [0..1] (guaranteed 100% seamless tiling)."""
    rng = np.random.default_rng(seed)
    yy, xx = np.meshgrid(
        np.linspace(0.0, 2.0 * np.pi, size, endpoint=False),
        np.linspace(0.0, 2.0 * np.pi, size, endpoint=False),
        indexing="ij",
    )
    acc = np.zeros((size, size), dtype=np.float32)
    amp_sum = 0.0
    for idx, freq in enumerate(octaves):
        amp = 0.5 ** idx
        amp_sum += amp
        p1 = rng.uniform(0.0, 2.0 * np.pi)
        p2 = rng.uniform(0.0, 2.0 * np.pi)
        p3 = rng.uniform(0.0, 2.0 * np.pi)
        wave = (
            np.sin(freq * xx + p1) * np.cos(freq * yy + p2)
            + 0.6 * np.sin(freq * (xx + yy) + p3)
            + 0.4 * np.cos(freq * (xx - yy) - p1)
        )
        acc += amp * wave.astype(np.float32)
    acc = (acc - acc.min()) / max(float(acc.max() - acc.min()), 1e-6)
    return acc


def _generate_kiln_brick_124_maps(tex_dir_win: str, size: int = 512) -> dict[str, bpy.types.Image]:
    """Generate authentic 1:2:4 Harappan English-bond baked brick maps (~1.12m x 1.12m tile)."""
    albedo_path = os.path.join(tex_dir_win, "kiln_brick_124_albedo.png")
    normal_path = os.path.join(tex_dir_win, "kiln_brick_124_normal.png")
    rough_path = os.path.join(tex_dir_win, "kiln_brick_124_roughness.png")

    # 1.12 m tile = 14 courses high (14 * 0.08m incl mortar), 4 stretchers (0.28m) or 8 headers (0.14m)
    courses = 16
    yy, xx = np.meshgrid(
        np.linspace(0.0, 1.0, size, endpoint=False),
        np.linspace(0.0, 1.0, size, endpoint=False),
        indexing="ij",
    )
    row_f = yy * courses
    row_idx = np.floor(row_f).astype(np.int32)
    row_local = row_f - row_idx

    # Alternate stretcher course (4 bricks across, 28 cm) and header course (8 bricks across, 14 cm) -> 1:2:4 ratio!
    is_header = (row_idx % 2) == 1
    cols = np.where(is_header, 8.0, 4.0)
    stagger = np.where(is_header, 0.25, ((row_idx // 2) % 2) * 0.5)
    col_f = (xx * cols) + stagger
    col_idx = np.floor(col_f).astype(np.int32) % np.where(is_header, 8, 4)
    col_local = col_f - np.floor(col_f)

    # Mortar mask (recessed joints ~1 cm)
    mortar_y = np.minimum(row_local, 1.0 - row_local)
    mortar_x = np.minimum(col_local, 1.0 - col_local) / np.where(is_header, 2.0, 1.0)
    edge_dist = np.minimum(mortar_y * 1.0, mortar_x * 3.5)
    brick_mask = np.clip((edge_dist - 0.055) / 0.045, 0.0, 1.0).astype(np.float32)

    # Deterministic per-brick kiln temperature hue/value jitter
    brick_hash = ((row_idx * 73856093) ^ (col_idx * 19349663)) & 0xFFFF
    brick_rand = (brick_hash.astype(np.float32) / 65535.0)
    grain = _tileable_fbm(size, seed=101, octaves=(6, 12, 24, 48))

    brick_r = 0.54 + 0.17 * brick_rand + 0.06 * (grain - 0.5)
    brick_g = 0.25 + 0.11 * brick_rand + 0.05 * (grain - 0.5)
    brick_b = 0.16 + 0.07 * brick_rand + 0.04 * (grain - 0.5)

    mortar_col = np.stack(
        [
            0.69 + 0.06 * (grain - 0.5),
            0.61 + 0.05 * (grain - 0.5),
            0.49 + 0.05 * (grain - 0.5),
        ],
        axis=-1,
    )
    brick_col = np.stack([brick_r, brick_g, brick_b], axis=-1)
    albedo_rgb = mortar_col * (1.0 - brick_mask[..., None]) + brick_col * brick_mask[..., None]
    albedo_rgba = np.concatenate([albedo_rgb, np.ones((size, size, 1), dtype=np.float32)], axis=-1)

    height = np.clip(brick_mask * (0.82 + 0.18 * grain) + (1.0 - brick_mask) * 0.22 * grain, 0.0, 1.0)
    normal_rgba = _height_to_normal_rgba(height, strength=3.4)

    rough_val = np.clip(0.83 * brick_mask + 0.94 * (1.0 - brick_mask) + 0.06 * (grain - 0.5), 0.55, 0.98)
    rough_rgba = np.stack([rough_val, rough_val, rough_val, np.ones_like(rough_val)], axis=-1)

    return {
        "albedo": _save_rgba_float_image("IVC_KilnBrick_Albedo", albedo_rgba, albedo_path, is_data=False),
        "normal": _save_rgba_float_image("IVC_KilnBrick_Normal", normal_rgba, normal_path, is_data=True),
        "roughness": _save_rgba_float_image("IVC_KilnBrick_Rough", rough_rgba, rough_path, is_data=True),
    }


def _generate_surface_maps(
    tex_dir_win: str,
    prefix: str,
    base_rgb: tuple[float, float, float],
    var_rgb: tuple[float, float, float],
    base_rough: float,
    bump_strength: float,
    seed: int,
    anisotropic_wood: bool = False,
    pottery_bands: bool = False,
    size: int = 512,
) -> dict[str, bpy.types.Image]:
    albedo_path = os.path.join(tex_dir_win, f"{prefix}_albedo.png")
    normal_path = os.path.join(tex_dir_win, f"{prefix}_normal.png")
    rough_path = os.path.join(tex_dir_win, f"{prefix}_roughness.png")

    noise_a = _tileable_fbm(size, seed=seed, octaves=(3, 6, 12, 24, 48))
    noise_b = _tileable_fbm(size, seed=seed + 37, octaves=(8, 16, 32, 64))

    if anisotropic_wood:
        yy, xx = np.meshgrid(
            np.linspace(0.0, 1.0, size, endpoint=False),
            np.linspace(0.0, 1.0, size, endpoint=False),
            indexing="ij",
        )
        rings = 0.5 + 0.5 * np.sin((yy * 26.0 + noise_a * 2.2) * np.pi * 2.0)
        plank_seam = np.clip(np.abs(np.sin(yy * 4.0 * np.pi)) * 14.0, 0.0, 1.0)
        pattern = (0.65 * rings + 0.35 * noise_b) * plank_seam
    elif pottery_bands:
        yy, _ = np.meshgrid(
            np.linspace(0.0, 1.0, size, endpoint=False),
            np.linspace(0.0, 1.0, size, endpoint=False),
            indexing="ij",
        )
        wheel_rings = 0.5 + 0.5 * np.sin(yy * 64.0 * np.pi)
        dark_band = ((np.abs(yy - 0.62) < 0.025) | (np.abs(yy - 0.68) < 0.015)).astype(np.float32)
        pattern = 0.7 * noise_a + 0.3 * wheel_rings
    else:
        pattern = 0.65 * noise_a + 0.35 * noise_b
        dark_band = None

    rgb = np.stack(
        [
            base_rgb[0] + var_rgb[0] * (pattern - 0.5),
            base_rgb[1] + var_rgb[1] * (pattern - 0.5),
            base_rgb[2] + var_rgb[2] * (pattern - 0.5),
        ],
        axis=-1,
    ).astype(np.float32)

    if pottery_bands:
        # Harappan dark iron-manganese painted slip band
        rgb = rgb * (1.0 - 0.72 * dark_band[..., None]) + np.array([0.11, 0.07, 0.06], dtype=np.float32) * (0.72 * dark_band[..., None])

    albedo_rgba = np.concatenate([np.clip(rgb, 0.02, 0.98), np.ones((size, size, 1), dtype=np.float32)], axis=-1)
    normal_rgba = _height_to_normal_rgba(pattern.astype(np.float32), strength=bump_strength)
    rough_val = np.clip(base_rough + 0.10 * (0.5 - pattern), 0.12, 0.98).astype(np.float32)
    rough_rgba = np.stack([rough_val, rough_val, rough_val, np.ones_like(rough_val)], axis=-1)

    return {
        "albedo": _save_rgba_float_image(f"IVC_{prefix}_Albedo", albedo_rgba, albedo_path, is_data=False),
        "normal": _save_rgba_float_image(f"IVC_{prefix}_Normal", normal_rgba, normal_path, is_data=True),
        "roughness": _save_rgba_float_image(f"IVC_{prefix}_Rough", rough_rgba, rough_path, is_data=True),
    }


def _build_principled_material(
    name: str,
    maps: dict[str, bpy.types.Image] | None,
    base_color: tuple[float, float, float, float] = (0.8, 0.8, 0.8, 1.0),
    roughness: float = 0.8,
    metallic: float = 0.0,
    ior: float = 1.5,
    alpha: float = 1.0,
) -> bpy.types.Material:
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out_node = nt.nodes.new("ShaderNodeOutputMaterial")
    out_node.location = (420, 0)

    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.location = (80, 0)
    bsdf.inputs["Base Color"].default_value = base_color
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if "IOR" in bsdf.inputs:
        bsdf.inputs["IOR"].default_value = ior
    if "Alpha" in bsdf.inputs:
        bsdf.inputs["Alpha"].default_value = alpha
    nt.links.new(bsdf.outputs["BSDF"], out_node.inputs["Surface"])

    if maps is not None:
        tex_alb = nt.nodes.new("ShaderNodeTexImage")
        tex_alb.name = "Tex_Albedo"
        tex_alb.location = (-360, 220)
        tex_alb.image = maps["albedo"]
        nt.links.new(tex_alb.outputs["Color"], bsdf.inputs["Base Color"])

        tex_rgh = nt.nodes.new("ShaderNodeTexImage")
        tex_rgh.name = "Tex_Roughness"
        tex_rgh.location = (-360, -20)
        tex_rgh.image = maps["roughness"]
        nt.links.new(tex_rgh.outputs["Color"], bsdf.inputs["Roughness"])

        tex_nrm = nt.nodes.new("ShaderNodeTexImage")
        tex_nrm.name = "Tex_Normal"
        tex_nrm.location = (-600, -260)
        tex_nrm.image = maps["normal"]

        nrm_node = nt.nodes.new("ShaderNodeNormalMap")
        nrm_node.location = (-260, -260)
        nrm_node.inputs["Strength"].default_value = 1.0
        nt.links.new(tex_nrm.outputs["Color"], nrm_node.inputs["Color"])
        nt.links.new(nrm_node.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def _generate_sandstone_tile_maps(tex_dir_win: str, size: int = 512) -> dict[str, bpy.types.Image]:
    """Generate sun-bleached alluvial sandstone/gypsum courtyard deck tiles (~1.12m x 1.12m = 3x3 dressed pavers)."""
    albedo_path = os.path.join(tex_dir_win, "sandstone_bleached_tiles_albedo.png")
    normal_path = os.path.join(tex_dir_win, "sandstone_bleached_tiles_normal.png")
    rough_path = os.path.join(tex_dir_win, "sandstone_bleached_tiles_roughness.png")

    yy, xx = np.meshgrid(
        np.linspace(0.0, 1.0, size, endpoint=False),
        np.linspace(0.0, 1.0, size, endpoint=False),
        indexing="ij",
    )
    rows = 3.0
    cols = 3.0
    rf = yy * rows
    ri = np.floor(rf).astype(np.int32)
    rl = rf - ri
    cf = xx * cols + (ri % 2) * 0.5
    ci = np.floor(cf).astype(np.int32) % 3
    cl = cf - np.floor(cf)

    joint = np.minimum(np.minimum(rl, 1.0 - rl), np.minimum(cl, 1.0 - cl))
    tile_mask = np.clip((joint - 0.022) / 0.020, 0.0, 1.0).astype(np.float32)

    thash = ((ri * 73856093) ^ (ci * 19349663)) & 0xFFFF
    trand = thash.astype(np.float32) / 65535.0
    grain = _tileable_fbm(size, seed=808, octaves=(4, 8, 16, 32))
    grunge = _tileable_fbm(size, seed=809, octaves=(3, 6, 12))

    # Sun-bleached warm cream/ochre sandstone contrasting cleanly against darker inner tank kiln brick
    tr = 0.80 + 0.09 * trand + 0.06 * (grain - 0.5)
    tg = 0.72 + 0.08 * trand + 0.05 * (grain - 0.5)
    tb = 0.57 + 0.07 * trand + 0.04 * (grain - 0.5)
    tile_rgb = np.stack([tr, tg, tb], axis=-1)
    joint_rgb = np.array([0.52, 0.45, 0.36], dtype=np.float32)[None, None, :]
    albedo_rgb = np.clip(joint_rgb * (1.0 - tile_mask[..., None]) + tile_rgb * tile_mask[..., None], 0.05, 0.96)
    albedo_rgba = np.concatenate([albedo_rgb.astype(np.float32), np.ones((size, size, 1), dtype=np.float32)], axis=-1)

    height = np.clip(tile_mask * (0.84 + 0.16 * grain) + (1.0 - tile_mask) * 0.25, 0.0, 1.0).astype(np.float32)
    normal_rgba = _height_to_normal_rgba(height, strength=2.6)

    # +/- 0.14 grunge variation in Non-Color roughness
    rough_val = np.clip(0.68 + 0.16 * (grunge - 0.5) + 0.20 * (1.0 - tile_mask), 0.44, 0.95).astype(np.float32)
    rough_rgba = np.stack([rough_val, rough_val, rough_val, np.ones_like(rough_val)], axis=-1)

    return {
        "albedo": _save_rgba_float_image("IVC_SandstoneTiles_Albedo", albedo_rgba, albedo_path, is_data=False),
        "normal": _save_rgba_float_image("IVC_SandstoneTiles_Normal", normal_rgba, normal_path, is_data=True),
        "roughness": _save_rgba_float_image("IVC_SandstoneTiles_Rough", rough_rgba, rough_path, is_data=True),
    }


def _generate_woven_cloth_maps(
    tex_dir_win: str,
    prefix: str,
    base_rgb: tuple[float, float, float],
    trim_rgb: tuple[float, float, float],
    seed: int,
    size: int = 512,
) -> dict[str, bpy.types.Image]:
    """Generate woven Indus cotton textile maps (madder-red / turmeric-ochre) with subtle Harappan border motifs."""
    albedo_path = os.path.join(tex_dir_win, f"{prefix}_albedo.png")
    normal_path = os.path.join(tex_dir_win, f"{prefix}_normal.png")
    rough_path = os.path.join(tex_dir_win, f"{prefix}_roughness.png")

    yy, xx = np.meshgrid(
        np.linspace(0.0, 1.0, size, endpoint=False),
        np.linspace(0.0, 1.0, size, endpoint=False),
        indexing="ij",
    )
    weave = 0.5 + 0.25 * np.sin(xx * 96.0 * np.pi) + 0.25 * np.sin(yy * 96.0 * np.pi)
    folds = 0.5 + 0.5 * np.sin(xx * 8.0 * np.pi + 0.4 * np.sin(yy * 4.0 * np.pi))
    noise = _tileable_fbm(size, seed=seed, octaves=(4, 8, 16, 32))

    # Subtle Priest-King style trefoil/dot & border band accents
    border = ((np.abs(yy - 0.12) < 0.025) | (np.abs(yy - 0.88) < 0.025)).astype(np.float32)
    gx = (xx * 6.0) - np.floor(xx * 6.0) - 0.5
    gy = (yy * 6.0) - np.floor(yy * 6.0) - 0.5
    rosette = ((gx * gx + gy * gy) < 0.012).astype(np.float32) * 0.55
    motif = np.clip(border + rosette * (1.0 - border), 0.0, 1.0)

    shade = 0.88 + 0.16 * folds + 0.10 * (noise - 0.5)
    cloth_rgb = np.stack(
        [base_rgb[0] * shade, base_rgb[1] * shade, base_rgb[2] * shade],
        axis=-1,
    )
    trim_col = np.array(trim_rgb, dtype=np.float32)[None, None, :]
    albedo_rgb = np.clip(cloth_rgb * (1.0 - 0.75 * motif[..., None]) + trim_col * (0.75 * motif[..., None]), 0.04, 0.96)
    albedo_rgba = np.concatenate([albedo_rgb.astype(np.float32), np.ones((size, size, 1), dtype=np.float32)], axis=-1)

    height = np.clip(0.55 * folds + 0.30 * weave + 0.15 * noise, 0.0, 1.0).astype(np.float32)
    normal_rgba = _height_to_normal_rgba(height, strength=1.8)
    rough_val = np.clip(0.84 + 0.10 * (0.5 - folds) + 0.06 * (noise - 0.5), 0.65, 0.97).astype(np.float32)
    rough_rgba = np.stack([rough_val, rough_val, rough_val, np.ones_like(rough_val)], axis=-1)

    return {
        "albedo": _save_rgba_float_image(f"IVC_{prefix}_Albedo", albedo_rgba, albedo_path, is_data=False),
        "normal": _save_rgba_float_image(f"IVC_{prefix}_Normal", normal_rgba, normal_path, is_data=True),
        "roughness": _save_rgba_float_image(f"IVC_{prefix}_Rough", rough_rgba, rough_path, is_data=True),
    }


def ensure_harappan_material_library(tex_dir_win: str) -> dict[str, bpy.types.Material]:
    """Build or load all canonical Mature Harappan USDPreviewSurface materials."""
    os.makedirs(tex_dir_win, exist_ok=True)

    brick_maps = _generate_kiln_brick_124_maps(tex_dir_win)
    plaster_maps = _generate_surface_maps(
        tex_dir_win, "mud_plaster_alluvial",
        base_rgb=(0.74, 0.62, 0.46), var_rgb=(0.12, 0.10, 0.08),
        base_rough=0.90, bump_strength=1.6, seed=202,
    )
    bitumen_maps = _generate_surface_maps(
        tex_dir_win, "bitumen_seal",
        base_rgb=(0.075, 0.070, 0.068), var_rgb=(0.035, 0.032, 0.030),
        base_rough=0.45, bump_strength=1.9, seed=303,
    )
    gypsum_maps = _generate_surface_maps(
        tex_dir_win, "gypsum_mortar",
        base_rgb=(0.82, 0.77, 0.67), var_rgb=(0.10, 0.09, 0.07),
        base_rough=0.76, bump_strength=1.2, seed=404,
    )
    timber_maps = _generate_surface_maps(
        tex_dir_win, "teak_timber",
        base_rgb=(0.31, 0.19, 0.11), var_rgb=(0.14, 0.09, 0.06),
        base_rough=0.71, bump_strength=2.3, seed=505, anisotropic_wood=True,
    )
    pottery_maps = _generate_surface_maps(
        tex_dir_win, "terracotta_pottery",
        base_rgb=(0.67, 0.29, 0.18), var_rgb=(0.10, 0.06, 0.05),
        base_rough=0.54, bump_strength=1.3, seed=606, pottery_bands=True,
    )
    steatite_maps = _generate_surface_maps(
        tex_dir_win, "steatite_carved",
        base_rgb=(0.72, 0.59, 0.41), var_rgb=(0.09, 0.08, 0.06),
        base_rough=0.36, bump_strength=0.9, seed=707,
    )
    sandstone_maps = _generate_sandstone_tile_maps(tex_dir_win)
    madder_maps = _generate_woven_cloth_maps(
        tex_dir_win, "harappan_madder_cloth",
        base_rgb=(0.69, 0.19, 0.13), trim_rgb=(0.88, 0.74, 0.44), seed=901,
    )
    ochre_maps = _generate_woven_cloth_maps(
        tex_dir_win, "harappan_ochre_cloth",
        base_rgb=(0.77, 0.54, 0.23), trim_rgb=(0.24, 0.27, 0.36), seed=902,
    )
    bark_maps = _generate_surface_maps(
        tex_dir_win, "bark_harappan_tree",
        base_rgb=(0.38, 0.31, 0.24), var_rgb=(0.15, 0.12, 0.09),
        base_rough=0.89, bump_strength=2.8, seed=903, anisotropic_wood=True,
    )
    foliage_maps = _generate_surface_maps(
        tex_dir_win, "foliage_harappan_canopy",
        base_rgb=(0.24, 0.44, 0.18), var_rgb=(0.14, 0.18, 0.09),
        base_rough=0.67, bump_strength=2.1, seed=904,
    )

    return {
        "KilnBrick_124": _build_principled_material("KilnBrick_124", brick_maps, roughness=0.85, ior=1.52),
        "MudPlaster_Alluvial": _build_principled_material("MudPlaster_Alluvial", plaster_maps, roughness=0.90, ior=1.48),
        "Bitumen_Seal": _build_principled_material("Bitumen_Seal", bitumen_maps, roughness=0.45, ior=1.58),
        "Gypsum_Mortar": _build_principled_material("Gypsum_Mortar", gypsum_maps, roughness=0.76, ior=1.50),
        "Teak_Timber": _build_principled_material("Teak_Timber", timber_maps, roughness=0.71, ior=1.47),
        "Terracotta_Pottery": _build_principled_material("Terracotta_Pottery", pottery_maps, roughness=0.54, ior=1.52),
        "Steatite_Carved": _build_principled_material("Steatite_Carved", steatite_maps, roughness=0.36, ior=1.56),
        "Sandstone_Bleached_Tiles": _build_principled_material("Sandstone_Bleached_Tiles", sandstone_maps, roughness=0.68, ior=1.51),
        "Harappan_Madder_Cloth": _build_principled_material("Harappan_Madder_Cloth", madder_maps, roughness=0.84, ior=1.46),
        "Harappan_Ochre_Cloth": _build_principled_material("Harappan_Ochre_Cloth", ochre_maps, roughness=0.84, ior=1.46),
        "Bark_Harappan_Tree": _build_principled_material("Bark_Harappan_Tree", bark_maps, roughness=0.89, ior=1.49),
        "Foliage_Harappan_Canopy": _build_principled_material("Foliage_Harappan_Canopy", foliage_maps, roughness=0.67, ior=1.45),
        "GreatBath_Water": _build_principled_material(
            "GreatBath_Water",
            None,
            base_color=(0.18, 0.56, 0.54, 1.0),
            roughness=0.062,
            metallic=0.0,
            ior=1.333,
            alpha=0.06,
        ),
    }
