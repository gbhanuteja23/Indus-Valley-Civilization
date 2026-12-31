"""Modular Lower-Town Harappan Courtyard Architecture Generator (< 3,000 tris per building).

Generates 4 canonical Mature Harappan residential & craft modules centered at (0, 0, 0):
  1. `house_small_1f.usda`     (8.4 x 10.2 m, 1F battered brick facade, baffle entrance, open courtyard)
  2. `house_courtyard_2f.usda` (11.8 x 13.6 m, 2F courtyard house, timber gallery, exterior brick drain chute)
  3. `house_merchant_2f.usda`  (14.0 x 15.8 m, 2F merchant house, private courtyard brick well & bath platform)
  4. `workshop_pottery.usda`   (10.4 x 12.0 m, potter's courtyard, circular updraft brick kiln, storage jars)
"""

from __future__ import annotations

import math
import os
import sys
import bpy


def _add_recessed_door_wall(
    brick,
    timber,
    cx: float,
    y: float,
    total_w: float,
    wall_t: float,
    wall_h: float,
    door_x_offset: float = -1.6,
    door_w: float = 1.15,
    door_h: float = 2.15,
    batter: float = 0.94,
) -> None:
    """Build a blank street-facing battered Harappan brick wall with one recessed wooden-lintel doorway."""
    x_left = cx - total_w * 0.5
    x_right = cx + total_w * 0.5
    d0 = cx + door_x_offset - door_w * 0.5
    d1 = cx + door_x_offset + door_w * 0.5

    w_left = max(0.28, d0 - x_left)
    w_right = max(0.28, x_right - d1)
    brick.add_box(x_left + w_left * 0.5, y, wall_h * 0.5, w_left, wall_t, wall_h, batter_top=batter)
    brick.add_box(d1 + w_right * 0.5, y, wall_h * 0.5, w_right, wall_t, wall_h, batter_top=batter)

    top_h = max(0.28, wall_h - (door_h + 0.16))
    brick.add_box(cx + door_x_offset, y, door_h + 0.16 + top_h * 0.5, door_w + 0.08, wall_t * 0.95, top_h, batter_top=batter)
    # Teak lintel + recessed plank door shutter
    timber.add_box(cx + door_x_offset, y, door_h + 0.08, door_w + 0.42, wall_t + 0.04, 0.16)
    timber.add_box(cx + door_x_offset, y + 0.12, door_h * 0.5, door_w - 0.08, 0.08, door_h)


def _add_storage_jar(pottery, x: float, y: float, z0: float = 0.0, scale: float = 1.0) -> None:
    pottery.add_hollow_cylinder(x, y, z0, z0 + 0.52 * scale, r_inner=0.14 * scale, r_outer=0.25 * scale, segs=12)
    pottery.add_hollow_cylinder(x, y, z0 + 0.52 * scale, z0 + 0.68 * scale, r_inner=0.11 * scale, r_outer=0.18 * scale, segs=12)


def _add_exterior_stair(brick, x0: float, y0: float, z0: float, rise_total: float, steps: int = 9, along_y: bool = True) -> None:
    tread = 0.28
    step_w = 0.92
    rise = rise_total / steps
    for i in range(steps):
        h = (i + 1) * rise
        if along_y:
            brick.add_box(x0, y0 + i * tread, z0 + h * 0.5, step_w, tread + 0.01, h)
        else:
            brick.add_box(x0 + i * tread, y0, z0 + h * 0.5, tread + 0.01, step_w, h)


def _build_house_small_1f(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("HouseSmall1F_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("HouseSmall1F_Plaster", mats["MudPlaster_Alluvial"])
    timber = MeshAcc("HouseSmall1F_Timber", mats["Teak_Timber"])
    pottery = MeshAcc("HouseSmall1F_Pottery", mats["Terracotta_Pottery"])

    w, l, h = 8.4, 10.2, 3.25
    wt = 0.42

    # Plinth floor slab (raised +0.18 m above street flood level)
    brick.add_box(0.0, 0.0, 0.09, w + 0.16, l + 0.16, 0.18)
    plaster.add_box(0.0, 0.0, 0.19, w - 0.56, l - 0.56, 0.04)

    # Blank street-facing South wall (-Y) with recessed doorway + interior privacy baffle wall!
    _add_recessed_door_wall(brick, timber, 0.0, -l * 0.5 + wt * 0.5, w, wt, h, door_x_offset=-2.1)
    brick.add_box(-2.1, -l * 0.5 + 1.85, 1.35, 1.65, 0.28, 2.35)  # Harappan privacy baffle screen

    # North, East, West battered exterior brick walls
    brick.add_box(0.0, +l * 0.5 - wt * 0.5, h * 0.5, w, wt, h, batter_top=0.94)
    brick.add_box(-w * 0.5 + wt * 0.5, 0.0, h * 0.5, wt, l - wt * 2, h, batter_top=0.94)
    brick.add_box(+w * 0.5 - wt * 0.5, 0.0, h * 0.5, wt, l - wt * 2, h, batter_top=0.94)

    # L-shaped rooms wrapping open NE/central courtyard (X in [-0.6 .. +3.7], Y in [-1.8 .. +2.2] open to sky)
    plaster.add_box(0.0, +3.45, h + 0.08, w - 0.3, 3.0, 0.20)   # North room flat roof
    plaster.add_box(-2.35, -0.8, h + 0.08, 3.4, 5.6, 0.20)     # West wing flat roof
    plaster.add_box(+1.6, -3.7, h + 0.08, 4.6, 2.5, 0.20)      # South entry room flat roof

    # Interior courtyard room partitions
    plaster.add_box(0.0, +2.0, h * 0.5, w - 0.8, 0.28, h - 0.1)
    plaster.add_box(-0.7, -0.8, h * 0.5, 0.28, 5.5, h - 0.1)

    # Projecting Teak_Timber roof beam ends + roof parapet
    for ix in range(-3, 4):
        timber.add_box(ix * 1.15, +3.45, h - 0.06, 0.14, 3.3, 0.14)
    brick.add_box(0.0, -l * 0.5 + 0.20, h + 0.38, w - 0.12, 0.28, 0.48)
    brick.add_box(0.0, +l * 0.5 - 0.20, h + 0.38, w - 0.12, 0.28, 0.48)
    brick.add_box(-w * 0.5 + 0.20, 0.0, h + 0.38, 0.28, l - 0.40, 0.48)

    # Courtyard brick stair to flat roof terrace + terracotta water/grain jars + street drain outlet chute
    _add_exterior_stair(brick, +3.35, -1.6, 0.18, h - 0.18, steps=9, along_y=True)
    _add_storage_jar(pottery, +1.2, +1.3, z0=0.20, scale=1.0)
    _add_storage_jar(pottery, +1.85, +1.35, z0=0.20, scale=0.85)
    pottery.add_box(+2.4, -l * 0.5 - 0.04, 0.65, 0.22, 0.18, 1.10)  # Exterior drain chute

    objs = [o for o in [brick.finish(col), plaster.finish(col), timber.finish(col), pottery.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "house_small_1f.usda"),
        max_tris_budget=3000,
    )


def _build_house_courtyard_2f(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("House2F_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("House2F_Plaster", mats["MudPlaster_Alluvial"])
    timber = MeshAcc("House2F_Timber", mats["Teak_Timber"])
    pottery = MeshAcc("House2F_Pottery", mats["Terracotta_Pottery"])

    w, l = 11.8, 13.6
    h1, h2 = 3.20, 6.15
    wt = 0.48

    brick.add_box(0.0, 0.0, 0.11, w + 0.20, l + 0.20, 0.22)
    plaster.add_box(0.0, 0.0, 0.23, w - 0.6, l - 0.6, 0.04)

    # Lower-story battered KilnBrick_124 perimeter walls
    _add_recessed_door_wall(brick, timber, 0.0, -l * 0.5 + wt * 0.5, w, wt, h1, door_x_offset=-2.8)
    brick.add_box(0.0, +l * 0.5 - wt * 0.5, h1 * 0.5, w, wt, h1, batter_top=0.95)
    brick.add_box(-w * 0.5 + wt * 0.5, 0.0, h1 * 0.5, wt, l - wt * 2, h1, batter_top=0.95)
    brick.add_box(+w * 0.5 - wt * 0.5, 0.0, h1 * 0.5, wt, l - wt * 2, h1, batter_top=0.95)

    # Upper-story MudPlaster_Alluvial & brick wings around central 5.0m x 5.6m courtyard
    up_h = h2 - h1
    up_cz = h1 + up_h * 0.5
    # North 2F wing + West 2F wing + East 1F roof terrace!
    plaster.add_box(0.0, +4.7, up_cz, w - 0.24, 4.0, up_h)
    plaster.add_box(-3.85, -1.3, up_cz, 3.8, 8.0, up_h)
    brick.add_box(0.0, +l * 0.5 - 0.22, h2 + 0.26, w - 0.24, 0.30, 0.48)
    brick.add_box(-w * 0.5 + 0.22, +0.8, h2 + 0.26, 0.30, 11.8, 0.48)

    # Flat roofs at 1F (East/South terrace) and 2F (North/West wings)
    plaster.add_box(+1.9, -4.8, h1 + 0.10, 7.6, 3.8, 0.22)
    plaster.add_box(+3.9, +0.2, h1 + 0.10, 3.6, 6.2, 0.22)
    plaster.add_box(0.0, +4.7, h2 + 0.10, w - 0.24, 4.0, 0.22)
    plaster.add_box(-3.85, -1.3, h2 + 0.10, 3.8, 8.0, 0.22)

    # Upper courtyard Teak_Timber gallery posts & balustrade + clerestory grille vents
    for ix in (-1, 0, 1, 2):
        timber.add_box(ix * 1.65, +2.65, up_cz, 0.18, 0.18, up_h)
    timber.add_box(+0.8, +2.65, h1 + 0.95, 5.2, 0.10, 0.12)
    for iv in range(4):
        brick.add_box(-w * 0.5 - 0.01, -2.5 + iv * 1.4, h2 - 0.75, 0.12, 0.32, 0.48)

    # Courtyard staircase to 2F gallery + vertical terracotta wall drain chute on South street facade!
    _add_exterior_stair(brick, +2.2, -2.2, 0.22, h1 - 0.12, steps=10, along_y=True)
    pottery.add_box(-4.2, -l * 0.5 - 0.06, h2 * 0.48, 0.26, 0.22, h2 * 0.92)
    brick.add_box(-4.2, -l * 0.5 - 0.20, 0.26, 0.62, 0.48, 0.52)  # Street-side brick inspection catch-pit
    _add_storage_jar(pottery, +0.4, +1.8, z0=0.24, scale=1.05)
    _add_storage_jar(pottery, +1.1, +1.9, z0=0.24, scale=0.90)

    objs = [o for o in [brick.finish(col), plaster.finish(col), timber.finish(col), pottery.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "house_courtyard_2f.usda"),
        max_tris_budget=3000,
    )


def _build_house_merchant_2f(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("HouseMerchant_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("HouseMerchant_Plaster", mats["MudPlaster_Alluvial"])
    gypsum = MeshAcc("HouseMerchant_Gypsum", mats["Gypsum_Mortar"])
    timber = MeshAcc("HouseMerchant_Timber", mats["Teak_Timber"])
    pottery = MeshAcc("HouseMerchant_Pottery", mats["Terracotta_Pottery"])

    w, l = 14.0, 15.8
    h1, h2 = 3.35, 6.40
    wt = 0.52

    brick.add_box(0.0, 0.0, 0.12, w + 0.24, l + 0.24, 0.24)
    gypsum.add_box(0.0, 0.0, 0.25, 6.2, 6.8, 0.05)  # Paved central merchant courtyard

    # Full perimeter 1F battered brick walls
    _add_recessed_door_wall(brick, timber, 0.0, -l * 0.5 + wt * 0.5, w, wt, h1, door_x_offset=0.0, door_w=1.45)
    brick.add_box(0.0, -l * 0.5 + 2.1, 1.45, 2.2, 0.34, 2.5)  # Porter vestibule baffle
    brick.add_box(0.0, +l * 0.5 - wt * 0.5, h1 * 0.5, w, wt, h1, batter_top=0.94)
    brick.add_box(-w * 0.5 + wt * 0.5, 0.0, h1 * 0.5, wt, l - wt * 2, h1, batter_top=0.94)
    brick.add_box(+w * 0.5 - wt * 0.5, 0.0, h1 * 0.5, wt, l - wt * 2, h1, batter_top=0.94)

    # U-shaped 2-story courtyard wings (North, East, West) + 1F South vestibule terrace
    up_h = h2 - h1
    up_cz = h1 + up_h * 0.5
    brick.add_box(0.0, +5.6, up_cz, w - 0.20, 4.3, up_h, batter_top=0.96)
    plaster.add_box(-5.0, -0.8, up_cz, 3.7, 8.6, up_h)
    plaster.add_box(+5.0, -0.8, up_cz, 3.7, 8.6, up_h)

    # Flat roofs + parapets
    plaster.add_box(0.0, -5.8, h1 + 0.11, w - 0.4, 3.8, 0.22)
    plaster.add_box(0.0, +5.6, h2 + 0.11, w - 0.20, 4.3, 0.22)
    plaster.add_box(-5.0, -0.8, h2 + 0.11, 3.7, 8.6, 0.22)
    plaster.add_box(+5.0, -0.8, h2 + 0.11, 3.7, 8.6, 0.22)
    brick.add_box(0.0, +l * 0.5 - 0.22, h2 + 0.34, w - 0.2, 0.32, 0.48)
    brick.add_box(0.0, -l * 0.5 + 0.22, h1 + 0.34, w - 0.2, 0.32, 0.48)

    # Private cylindrical baked-brick courtyard well + waterproofed bathing platform!
    brick.add_hollow_cylinder(-1.4, +1.2, 0.24, 1.02, r_inner=0.48, r_outer=0.68, segs=16)
    gypsum.add_box(+1.4, +1.8, 0.34, 1.9, 1.9, 0.18)
    brick.add_box(+1.4, +2.72, 0.52, 1.9, 0.14, 0.24)

    # Timber loggia columns + courtyard stair + exterior vertical brick drain chute
    for iy in (-1, 0, 1):
        timber.add_box(-3.1, iy * 2.2, up_cz, 0.20, 0.20, up_h)
        timber.add_box(+3.1, iy * 2.2, up_cz, 0.20, 0.20, up_h)
    _add_exterior_stair(brick, -2.5, -3.2, 0.24, h1 - 0.12, steps=10, along_y=True)
    pottery.add_box(+5.2, -l * 0.5 - 0.06, h2 * 0.48, 0.26, 0.22, h2 * 0.92)
    _add_storage_jar(pottery, -2.2, +2.4, z0=0.25, scale=1.1)
    _add_storage_jar(pottery, +2.3, -1.6, z0=0.25, scale=0.95)

    objs = [
        o for o in [
            brick.finish(col), plaster.finish(col), gypsum.finish(col),
            timber.finish(col), pottery.finish(col),
        ] if o
    ]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "house_merchant_2f.usda"),
        max_tris_budget=3000,
    )


def _build_workshop_pottery(mats: dict, export_usda, win_root: str) -> dict:
    from gen_great_bath import MeshAcc

    export_usda.clear_scene_meshes_and_unused()
    col = bpy.context.scene.collection
    brick = MeshAcc("Workshop_Brick", mats["KilnBrick_124"])
    plaster = MeshAcc("Workshop_Plaster", mats["MudPlaster_Alluvial"])
    timber = MeshAcc("Workshop_Timber", mats["Teak_Timber"])
    pottery = MeshAcc("Workshop_Pottery", mats["Terracotta_Pottery"])

    w, l = 10.4, 12.0
    brick.add_box(0.0, 0.0, 0.08, w + 0.16, l + 0.16, 0.16)

    # Low battered courtyard compound wall (2.15 m) + covered North potter's shed (3.2 m)
    wall_h = 2.15
    _add_recessed_door_wall(brick, timber, 0.0, -l * 0.5 + 0.21, w, 0.42, wall_h, door_x_offset=+2.2, door_w=1.6, door_h=1.95)
    brick.add_box(-w * 0.5 + 0.21, -1.8, wall_h * 0.5, 0.42, 8.2, wall_h, batter_top=0.94)
    brick.add_box(+w * 0.5 - 0.21, -1.8, wall_h * 0.5, 0.42, 8.2, wall_h, batter_top=0.94)

    shed_h = 3.20
    brick.add_box(0.0, +3.9, shed_h * 0.5, w, 4.1, shed_h, batter_top=0.95)
    plaster.add_box(0.0, +3.9, shed_h + 0.10, w + 0.1, 4.2, 0.20)
    # Open timber-shaded work porch facing the kiln yard
    for ix in (-3.2, 0.0, +3.2):
        timber.add_box(ix, +1.0, 1.45, 0.18, 0.18, 2.75)
    timber.add_box(0.0, +1.45, 2.86, 8.4, 1.6, 0.14)

    # Circular updraft Harappan pottery kiln (X = -2.2, Y = -2.2) with stepped dome & stoke tunnel
    brick.add_hollow_cylinder(-2.2, -2.2, 0.16, 1.25, r_inner=0.78, r_outer=1.08, segs=18)
    plaster.add_hollow_cylinder(-2.2, -2.2, 1.25, 1.72, r_inner=0.38, r_outer=0.88, segs=18)
    brick.add_box(-2.2, -3.45, 0.48, 0.72, 0.65, 0.64)  # Kiln firebox stoke arch

    # Timber pottery drying shelves + clusters of wheel-thrown red-slip Harappan vessels
    for shelf_z in (0.55, 1.15):
        timber.add_box(+2.8, -1.2, shelf_z, 2.6, 0.68, 0.06)
    for px in (+1.65, +3.95):
        timber.add_box(px, -1.2, 0.72, 0.10, 0.64, 1.28)

    for jx, jy, sc in [
        (+2.1, -1.2, 0.65), (+2.8, -1.2, 0.70), (+3.5, -1.2, 0.60),
        (+1.8, -3.6, 1.10), (+2.6, -3.8, 0.95), (+3.3, -3.5, 1.05),
    ]:
        z_base = 0.58 if abs(jy + 1.2) < 0.1 else 0.16
        _add_storage_jar(pottery, jx, jy, z0=z_base, scale=sc)

    objs = [o for o in [brick.finish(col), plaster.finish(col), timber.finish(col), pottery.finish(col)] if o]
    return export_usda.export_kit_usda(
        objs,
        os.path.join(win_root, "assets", "ivc", "kits_usda", "workshop_pottery.usda"),
        max_tris_budget=3000,
    )


def build_all_houses(win_root: str) -> dict:
    tools_dir = os.path.join(win_root, "tools", "blender_ivc")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)

    import mat_library
    import export_usda

    tex_dir = os.path.join(win_root, "assets", "ivc", "textures")
    mats = mat_library.ensure_harappan_material_library(tex_dir)

    results = {
        "house_small_1f": _build_house_small_1f(mats, export_usda, win_root),
        "house_courtyard_2f": _build_house_courtyard_2f(mats, export_usda, win_root),
        "house_merchant_2f": _build_house_merchant_2f(mats, export_usda, win_root),
        "workshop_pottery": _build_workshop_pottery(mats, export_usda, win_root),
    }
    # Leave the 2-story courtyard house framed in VIEW_3D for milestone inspection
    export_usda.frame_viewport_on_objects(list(bpy.data.objects), azimuth_deg=-36.0, elevation_deg=30.0)
    return results
