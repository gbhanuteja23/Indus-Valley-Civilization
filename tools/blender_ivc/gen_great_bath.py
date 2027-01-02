"""Hero Asset Generator: The Great Bath of Mohenjo-daro (Mature Harappan c. 2500 BCE).

Dimensions & Archaeological Features:
  - Sunken watertight brick tank: 12.0 m (N-S) x 7.0 m (E-W) x 2.4 m deep
  - Gypsum-mortar brick basin floor + exposed 2.5 cm Bitumen_Seal waterproofing course
  - Northern & Southern 10-tread brick staircases with bottom full-width masonry foot-ledges
  - Shallow dielectric water plane (`GreatBath_Water`) at -0.45 m below rim (1.95 m water depth)
  - Paved brick promenade + 22-pier rectangular brick colonnade supporting flat Teak_Timber roof
  - Eastern double-walled cylindrical brick supply-well chamber + brick feed channel
  - Southwest corbelled-arch brick outlet drain culvert (~1.8 m high stepped brick vault)
  - Strictly flat Harappan roofs (zero palaces, zero temples, zero 2nd-century CE Kushan stupa)
"""

from __future__ import annotations

import math
import os
import sys
import bpy
import bmesh


class MeshAcc:
    """Fast BMesh primitive accumulator per material for clean, low-draw-call modular assets."""

    def __init__(self, name: str, mat: bpy.types.Material):
        self.name = name
        self.mat = mat
        self.bm = bmesh.new()

    def add_box(
        self,
        cx: float,
        cy: float,
        cz: float,
        sx: float,
        sy: float,
        sz: float,
        batter_top: float = 1.0,
    ) -> None:
        """Add an axis-aligned box centered at (cx, cy, cz) with full extents (sx, sy, sz) and optional top taper."""
        hx0, hy0 = sx * 0.5, sy * 0.5
        hx1, hy1 = hx0 * batter_top, hy0 * batter_top
        z0, z1 = cz - sz * 0.5, cz + sz * 0.5

        coords = [
            (cx - hx0, cy - hy0, z0),
            (cx + hx0, cy - hy0, z0),
            (cx + hx0, cy + hy0, z0),
            (cx - hx0, cy + hy0, z0),
            (cx - hx1, cy - hy1, z1),
            (cx + hx1, cy - hy1, z1),
            (cx + hx1, cy + hy1, z1),
            (cx - hx1, cy + hy1, z1),
        ]
        v = [self.bm.verts.new(c) for c in coords]
        faces = [
            (v[0], v[3], v[2], v[1]),
            (v[4], v[5], v[6], v[7]),
            (v[0], v[1], v[5], v[4]),
            (v[1], v[2], v[6], v[5]),
            (v[2], v[3], v[7], v[6]),
            (v[3], v[0], v[4], v[7]),
        ]
        for f in faces:
            self.bm.faces.new(f)

    def add_beveled_box(
        self,
        cx: float,
        cy: float,
        cz: float,
        sx: float,
        sy: float,
        sz: float,
        batter_top: float = 1.0,
        bevel_m: float = 0.022,
    ) -> None:
        """Add an edge-chamfered architectural box catching crisp specular rim light (1-segment bevel)."""
        hx0, hy0 = sx * 0.5, sy * 0.5
        hx1, hy1 = hx0 * batter_top, hy0 * batter_top
        z0, z1 = cz - sz * 0.5, cz + sz * 0.5
        coords = [
            (cx - hx0, cy - hy0, z0),
            (cx + hx0, cy - hy0, z0),
            (cx + hx0, cy + hy0, z0),
            (cx - hx0, cy + hy0, z0),
            (cx - hx1, cy - hy1, z1),
            (cx + hx1, cy - hy1, z1),
            (cx + hx1, cy + hy1, z1),
            (cx - hx1, cy + hy1, z1),
        ]
        v = [self.bm.verts.new(c) for c in coords]
        new_faces = []
        for f in [
            (v[0], v[3], v[2], v[1]),
            (v[4], v[5], v[6], v[7]),
            (v[0], v[1], v[5], v[4]),
            (v[1], v[2], v[6], v[5]),
            (v[2], v[3], v[7], v[6]),
            (v[3], v[0], v[4], v[7]),
        ]:
            nf = self.bm.faces.new(f)
            nf.smooth = True
            new_faces.append(nf)

        if bevel_m > 1e-4:
            edge_set = set()
            for nf in new_faces:
                for e in nf.edges:
                    edge_set.add(e)
            res = bmesh.ops.bevel(
                self.bm,
                geom=list(v) + list(edge_set),
                offset=min(bevel_m, min(sx, sy, sz) * 0.28),
                offset_type="OFFSET",
                segments=1,
                profile=0.5,
                affect="EDGES",
            )
            for bf in res.get("faces", []):
                bf.smooth = True

    def add_drape_curtain(
        self,
        cx: float,
        cy: float,
        z_top: float,
        width: float,
        height: float,
        along_y: bool,
        pleats: int = 7,
    ) -> None:
        """Add a double-sided softly pleated Harappan woven cotton drape hanging inside a colonnade bay."""
        thick = 0.025
        rows = 5
        grid_f, grid_b = [], []
        for ir in range(rows + 1):
            fv = ir / rows
            z = z_top - fv * height
            sag = math.sin(fv * math.pi) * 0.045
            rf, rb = [], []
            for ic in range(pleats + 1):
                fu = -0.5 + ic / pleats
                pleat_wave = math.sin((ic / pleats) * pleats * math.pi) * 0.032 * (0.35 + 0.65 * fv)
                span = fu * width
                off = pleat_wave + sag
                if along_y:
                    rf.append(self.bm.verts.new((cx + off - thick * 0.5, cy + span, z)))
                    rb.append(self.bm.verts.new((cx + off + thick * 0.5, cy + span, z)))
                else:
                    rf.append(self.bm.verts.new((cx + span, cy + off - thick * 0.5, z)))
                    rb.append(self.bm.verts.new((cx + span, cy + off + thick * 0.5, z)))
            grid_f.append(rf)
            grid_b.append(rb)

        for ir in range(rows):
            for ic in range(pleats):
                f1 = self.bm.faces.new((grid_f[ir][ic], grid_f[ir + 1][ic], grid_f[ir + 1][ic + 1], grid_f[ir][ic + 1]))
                f2 = self.bm.faces.new((grid_b[ir][ic + 1], grid_b[ir + 1][ic + 1], grid_b[ir + 1][ic], grid_b[ir][ic]))
                f1.smooth = True
                f2.smooth = True

    def add_hollow_cylinder(
        self,
        cx: float,
        cy: float,
        z0: float,
        z1: float,
        r_inner: float,
        r_outer: float,
        segs: int = 24,
    ) -> None:
        ring_b_in, ring_b_out, ring_t_in, ring_t_out = [], [], [], []
        for i in range(segs):
            ang = (2.0 * math.pi * i) / segs
            ca, sa = math.cos(ang), math.sin(ang)
            ring_b_in.append(self.bm.verts.new((cx + r_inner * ca, cy + r_inner * sa, z0)))
            ring_b_out.append(self.bm.verts.new((cx + r_outer * ca, cy + r_outer * sa, z0)))
            ring_t_in.append(self.bm.verts.new((cx + r_inner * ca, cy + r_inner * sa, z1)))
            ring_t_out.append(self.bm.verts.new((cx + r_outer * ca, cy + r_outer * sa, z1)))

        for i in range(segs):
            ni = (i + 1) % segs
            self.bm.faces.new((ring_b_out[i], ring_b_out[ni], ring_t_out[ni], ring_t_out[i]))
            self.bm.faces.new((ring_b_in[ni], ring_b_in[i], ring_t_in[i], ring_t_in[ni]))
            self.bm.faces.new((ring_t_in[i], ring_t_out[i], ring_t_out[ni], ring_t_in[ni]))
            self.bm.faces.new((ring_b_out[i], ring_b_in[i], ring_b_in[ni], ring_b_out[ni]))

    def add_subdivided_water_plane(
        self,
        cx: float,
        cy: float,
        z: float,
        sx: float,
        sy: float,
        nx: int = 16,
        ny: int = 24,
    ) -> None:
        grid = []
        for iy in range(ny + 1):
            row = []
            fy = -0.5 + iy / ny
            for ix in range(nx + 1):
                fx = -0.5 + ix / nx
                row.append(self.bm.verts.new((cx + fx * sx, cy + fy * sy, z)))
            grid.append(row)
        for iy in range(ny):
            for ix in range(nx):
                self.bm.faces.new((grid[iy][ix], grid[iy][ix + 1], grid[iy + 1][ix + 1], grid[iy + 1][ix]))

    def finish(self, collection: bpy.types.Collection) -> bpy.types.Object | None:
        if len(self.bm.faces) == 0:
            self.bm.free()
            return None
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        me.materials.append(self.mat)
        obj = bpy.data.objects.new(self.name, me)
        collection.objects.link(obj)
        return obj


def build_great_bath(win_root: str) -> dict:
    tools_dir = os.path.join(win_root, "tools", "blender_ivc")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)

    import mat_library
    import export_usda

    export_usda.clear_scene_meshes_and_unused()
    tex_dir = os.path.join(win_root, "assets", "ivc", "textures")
    mats = mat_library.ensure_harappan_material_library(tex_dir)
    col = bpy.context.scene.collection

    brick = MeshAcc("GreatBath_BrickMasonry", mats["KilnBrick_124"])
    sandstone = MeshAcc("GreatBath_SandstoneDeck", mats["Sandstone_Bleached_Tiles"])
    gypsum = MeshAcc("GreatBath_GypsumPaving", mats["Gypsum_Mortar"])
    bitumen = MeshAcc("GreatBath_BitumenSeal", mats["Bitumen_Seal"])
    plaster = MeshAcc("GreatBath_MudPlaster", mats["MudPlaster_Alluvial"])
    timber = MeshAcc("GreatBath_TeakTimber", mats["Teak_Timber"])
    pottery = MeshAcc("GreatBath_TerracottaVessels", mats["Terracotta_Pottery"])
    drapes = MeshAcc("GreatBath_MadderDrapes", mats["Harappan_Madder_Cloth"])
    water = MeshAcc("GreatBath_WaterSurface", mats["GreatBath_Water"])

    # --- 1. Sunken Tank (7.0 m E-W [X] x 12.0 m N-S [Y] x 2.4 m deep [Z: -2.40 .. 0.00]) ---
    tank_w, tank_l, tank_d = 7.0, 12.0, 2.4
    hx, hy = tank_w * 0.5, tank_l * 0.5  # 3.5 m, 6.0 m

    # Watertight brick & gypsum-mortar basin floor
    gypsum.add_box(0.0, 0.0, -tank_d - 0.14, tank_w + 0.84, tank_l + 0.84, 0.28)
    brick.add_box(0.0, 0.0, -tank_d + 0.035, tank_w - 0.04, tank_l - 0.04, 0.07)

    # Inner tank lining walls (0.42 m thick) + 2.5 cm Bitumen_Seal damp-proof course + outer backing brick (0.56 m)
    wall_h = tank_d + 0.14
    wall_cz = -tank_d * 0.5 + 0.07
    brick.add_box(-(hx + 0.21), 0.0, wall_cz, 0.42, tank_l + 0.84, wall_h)
    brick.add_box(+(hx + 0.21), 0.0, wall_cz, 0.42, tank_l + 0.84, wall_h)
    bitumen.add_box(-(hx + 0.435), 0.0, wall_cz + 0.02, 0.04, tank_l + 0.92, wall_h + 0.02)
    bitumen.add_box(+(hx + 0.435), 0.0, wall_cz + 0.02, 0.04, tank_l + 0.92, wall_h + 0.02)
    brick.add_box(-(hx + 0.74), 0.0, wall_cz - 0.02, 0.56, tank_l + 1.96, wall_h - 0.04)
    brick.add_box(+(hx + 0.74), 0.0, wall_cz - 0.02, 0.56, tank_l + 1.96, wall_h - 0.04)

    # North & South tank end walls + bitumen seal
    brick.add_box(0.0, +(hy + 0.21), wall_cz, tank_w, 0.42, wall_h)
    brick.add_box(0.0, -(hy + 0.21), wall_cz, tank_w, 0.42, wall_h)
    bitumen.add_box(0.0, +(hy + 0.435), wall_cz + 0.02, tank_w + 0.92, 0.04, wall_h + 0.02)
    bitumen.add_box(0.0, -(hy + 0.435), wall_cz + 0.02, tank_w + 0.92, 0.04, wall_h + 0.02)
    brick.add_box(0.0, +(hy + 0.74), wall_cz - 0.02, tank_w + 1.96, 0.56, wall_h - 0.04)
    brick.add_box(0.0, -(hy + 0.74), wall_cz - 0.02, tank_w + 1.96, 0.56, wall_h - 0.04)

    # Beveled dressed Gypsum_Mortar rim coping & overhanging inner lip framing the tank perimeter
    gypsum.add_beveled_box(-(hx + 0.48), 0.0, 0.16, 1.08, tank_l + 2.16, 0.09, bevel_m=0.018)
    gypsum.add_beveled_box(+(hx + 0.48), 0.0, 0.16, 1.08, tank_l + 2.16, 0.09, bevel_m=0.018)
    gypsum.add_beveled_box(0.0, +(hy + 0.48), 0.16, tank_w + 0.12, 1.08, 0.09, bevel_m=0.018)
    gypsum.add_beveled_box(0.0, -(hy + 0.48), 0.16, tank_w + 0.12, 1.08, 0.09, bevel_m=0.018)

    # --- 2. Northern & Southern Stepped Brick Staircases + Masonry Foot-Ledges ---
    stair_w = 6.16
    num_steps = 10
    step_d = 0.25
    step_rise = (tank_d - 0.28) / num_steps
    for sign in (+1.0, -1.0):
        cheek_len = num_steps * step_d + 0.42
        cheek_cy = sign * (hy - cheek_len * 0.5)
        brick.add_beveled_box(-(stair_w * 0.5 + 0.21), cheek_cy, -tank_d * 0.5, 0.42, cheek_len, tank_d, bevel_m=0.015)
        brick.add_beveled_box(+(stair_w * 0.5 + 0.21), cheek_cy, -tank_d * 0.5, 0.42, cheek_len, tank_d, bevel_m=0.015)

        for s in range(num_steps):
            top_z = -0.10 - s * step_rise
            h = top_z - (-tank_d)
            if h <= 0.05:
                continue
            cy = sign * (hy - (s + 0.5) * step_d)
            brick.add_beveled_box(0.0, cy, -tank_d + h * 0.5, stair_w, step_d + 0.02, h, bevel_m=0.010)

        # Historically documented full-width masonry foot-ledge spanning the stair base!
        ledge_y = sign * (hy - num_steps * step_d - 0.21)
        brick.add_beveled_box(0.0, ledge_y, -tank_d + 0.175, tank_w - 0.04, 0.42, 0.35, bevel_m=0.014)
        gypsum.add_beveled_box(0.0, ledge_y, -tank_d + 0.365, tank_w - 0.04, 0.44, 0.04, bevel_m=0.010)

    # Water surface at Z = -0.45 m (~1.95 m deep water submerging bottom 8 steps & foot-ledges)
    water.add_subdivided_water_plane(0.0, 0.0, -0.45, tank_w - 0.04, tank_l - 0.04, nx=16, ny=26)

    # --- 3. Sun-Bleached Sandstone Promenade Deck & Layered 24-Pier Harappan Colonnade ---
    court_w, court_l = 16.4, 23.2
    west_slab_w = (court_w * 0.5) - (hx + 1.0)
    sandstone.add_box(-(hx + 1.0 + (west_slab_w + 3.6) * 0.5), 0.0, -0.12, west_slab_w + 3.6, court_l + 5.6, 0.28)
    sandstone.add_box(+(hx + 1.0 + (west_slab_w + 4.2) * 0.5), 0.0, -0.12, west_slab_w + 4.2, court_l + 5.6, 0.28)
    north_slab_l = (court_l * 0.5) - (hy + 1.0) + 2.8
    sandstone.add_box(0.0, +(hy + 1.0 + north_slab_l * 0.5), -0.12, tank_w + 2.0, north_slab_l, 0.28)
    sandstone.add_box(0.0, -(hy + 1.0 + north_slab_l * 0.5), -0.12, tank_w + 2.0, north_slab_l, 0.28)

    # Helper: Authentic Mature Harappan Stepped Plinth + Banded Beveled Pier + Bracket Capital
    pier_h = 3.92
    pier_x = 6.3
    pier_y_north = 9.1

    def _add_harappan_pier(px: float, py: float, bolster_along_y: bool) -> None:
        # 1. Stepped sandstone & brick plinth base (catches warm courtyard floor bounce)
        sandstone.add_beveled_box(px, py, 0.11, 1.02, 1.02, 0.18, bevel_m=0.022)
        brick.add_beveled_box(px, py, 0.28, 0.88, 0.88, 0.16, bevel_m=0.018)
        # 2. Tapered beveled kiln-brick shaft + two horizontal dressed sandstone tie-courses
        shaft_h = pier_h - 0.72
        brick.add_beveled_box(px, py, 0.36 + shaft_h * 0.5, 0.76, 0.76, shaft_h, batter_top=0.94, bevel_m=0.022)
        sandstone.add_beveled_box(px, py, 1.48, 0.80, 0.80, 0.11, bevel_m=0.014)
        sandstone.add_beveled_box(px, py, 2.68, 0.78, 0.78, 0.11, bevel_m=0.014)
        # 3. Stepped Harappan masonry capital + dark Teak_Timber corbel bolster
        brick.add_beveled_box(px, py, pier_h - 0.27, 0.86, 0.86, 0.16, bevel_m=0.018)
        sandstone.add_beveled_box(px, py, pier_h - 0.10, 0.98, 0.98, 0.18, bevel_m=0.020)
        bx, by = (0.76, 1.24) if bolster_along_y else (1.24, 0.76)
        timber.add_beveled_box(px, py, pier_h + 0.06, bx, by, 0.15, bevel_m=0.016)

    pier_coords_seen: set[tuple[int, int]] = set()
    for iy in range(-3, 4):
        py = iy * 2.85
        for sx in (-1.0, +1.0):
            px = sx * pier_x
            key = (int(round(px * 10)), int(round(py * 10)))
            if key not in pier_coords_seen:
                pier_coords_seen.add(key)
                _add_harappan_pier(px, py, bolster_along_y=True)
    for ix in (-2, -1, 0, 1, 2):
        px = ix * 2.52
        for sy in (-1.0, +1.0):
            py = sy * pier_y_north
            key = (int(round(px * 10)), int(round(py * 10)))
            if key not in pier_coords_seen:
                pier_coords_seen.add(key)
                _add_harappan_pier(px, py, bolster_along_y=False)

    # Continuous dark Teak_Timber architrave lintel beams & projecting rafter tails
    timber.add_beveled_box(-pier_x, 0.0, pier_h + 0.24, 0.68, 19.6, 0.24, bevel_m=0.018)
    timber.add_beveled_box(+pier_x, 0.0, pier_h + 0.24, 0.68, 19.6, 0.24, bevel_m=0.018)
    timber.add_beveled_box(0.0, +pier_y_north, pier_h + 0.24, 13.6, 0.68, 0.24, bevel_m=0.018)
    timber.add_beveled_box(0.0, -pier_y_north, pier_h + 0.24, 13.6, 0.68, 0.24, bevel_m=0.018)

    # Cross timber rafters spanning between colonnade piers and outer precinct walls (projecting 0.28m over courtyard!)
    for iy in range(-8, 9):
        ry = iy * 1.4
        timber.add_box(-7.75, ry, pier_h + 0.43, 4.2, 0.16, 0.18)
        timber.add_box(+7.75, ry, pier_h + 0.43, 4.2, 0.16, 0.18)
    for ix in range(-6, 7):
        rx = ix * 1.4
        timber.add_box(rx, +10.65, pier_h + 0.43, 0.16, 4.2, 0.18)
        timber.add_box(rx, -10.65, pier_h + 0.43, 0.16, 4.2, 0.18)

    # Warm Madder-Red Woven Cotton Drapes (`Harappan_Madder_Cloth`) inside shadowed gallery bays + teak rods
    for iy in (-2, 0, 2):
        by_mid = (iy - 0.5) * 2.85
        for sx in (-1.0, +1.0):
            gx = sx * (pier_x + 0.42)
            timber.add_box(gx, by_mid, 3.38, 0.08, 2.05, 0.08)
            drapes.add_drape_curtain(gx, by_mid, z_top=3.34, width=1.82, height=2.25, along_y=True)
    for ix in (-1, +1):
        bx_mid = ix * 2.52
        for sy in (-1.0, +1.0):
            gy = sy * (pier_y_north + 0.42)
            timber.add_box(bx_mid, gy, 3.38, 1.85, 0.08, 0.08)
            drapes.add_drape_curtain(bx_mid, gy, z_top=3.34, width=1.64, height=2.25, along_y=False)

    # Verandah alcove wooden benches & grouped wheel-thrown terracotta bathing vessels
    for by_bench in (-5.7, +5.7):
        for sx in (-1.0, +1.0):
            bx = sx * 8.65
            timber.add_beveled_box(bx, by_bench, 0.46, 0.56, 1.85, 0.08, bevel_m=0.012)
            timber.add_box(bx, by_bench - 0.72, 0.22, 0.48, 0.12, 0.42)
            timber.add_box(bx, by_bench + 0.72, 0.22, 0.48, 0.12, 0.42)
    for jx, jy, jh, jr in [
        (-8.8, -2.6, 0.72, 0.26), (-8.5, -2.0, 0.56, 0.21),
        (-8.8, +2.8, 0.76, 0.28), (+8.3, +6.8, 0.70, 0.25),
        (-4.2, +11.4, 0.68, 0.25), (+4.2, +11.4, 0.64, 0.23),
    ]:
        pottery.add_hollow_cylinder(jx, jy, 0.02, jh, r_inner=jr * 0.62, r_outer=jr, segs=16)

    # Flat MudPlaster_Alluvial verandah roofs + stepped cornice & Gypsum coping parapets (strictly flat Harappan roof!)
    roof_z = pier_h + 0.60
    plaster.add_box(-7.95, 0.0, roof_z, 3.9, 25.4, 0.22)
    plaster.add_box(+8.95, 0.0, roof_z, 5.9, 25.4, 0.22)
    plaster.add_box(0.0, +10.85, roof_z, 12.2, 3.9, 0.22)
    plaster.add_box(0.0, -10.85, roof_z, 12.2, 3.9, 0.22)

    # Stepped lightwell cornice molding + brick parapet + sun-bleached sandstone coping cap
    sandstone.add_beveled_box(-5.98, 0.0, roof_z + 0.12, 0.54, 19.1, 0.12, bevel_m=0.015)
    sandstone.add_beveled_box(+5.98, 0.0, roof_z + 0.12, 0.54, 19.1, 0.12, bevel_m=0.015)
    sandstone.add_beveled_box(0.0, +8.88, roof_z + 0.12, 12.5, 0.54, 0.12, bevel_m=0.015)
    sandstone.add_beveled_box(0.0, -8.88, roof_z + 0.12, 12.5, 0.54, 0.12, bevel_m=0.015)

    par_z = roof_z + 0.38
    brick.add_beveled_box(-6.12, 0.0, par_z, 0.38, 18.9, 0.42, bevel_m=0.016)
    brick.add_beveled_box(+6.12, 0.0, par_z, 0.38, 18.9, 0.42, bevel_m=0.016)
    brick.add_beveled_box(0.0, +9.02, par_z, 12.6, 0.38, 0.42, bevel_m=0.016)
    brick.add_beveled_box(0.0, -9.02, par_z, 12.6, 0.38, 0.42, bevel_m=0.016)
    gypsum.add_beveled_box(-6.12, 0.0, par_z + 0.24, 0.46, 19.0, 0.07, bevel_m=0.012)
    gypsum.add_beveled_box(+6.12, 0.0, par_z + 0.24, 0.46, 19.0, 0.07, bevel_m=0.012)
    gypsum.add_beveled_box(0.0, +9.02, par_z + 0.24, 12.7, 0.46, 0.07, bevel_m=0.012)
    gypsum.add_beveled_box(0.0, -9.02, par_z + 0.24, 12.7, 0.46, 0.07, bevel_m=0.012)

    # --- 4. Outer Battered Precinct Enclosure Walls & South Portal ---
    ext_h = 5.05
    brick.add_box(-9.9, 0.0, ext_h * 0.5, 1.12, 25.8, ext_h, batter_top=0.88)
    brick.add_box(+1.0, +12.8, ext_h * 0.5, 22.8, 1.12, ext_h, batter_top=0.88)
    brick.add_box(-6.4, -12.8, ext_h * 0.5, 8.2, 1.12, ext_h, batter_top=0.88)
    brick.add_box(0.0, -12.8, ext_h * 0.5, 2.2, 1.12, ext_h, batter_top=0.88)
    brick.add_box(+7.4, -12.8, ext_h * 0.5, 10.0, 1.12, ext_h, batter_top=0.88)
    brick.add_box(-1.7, -12.8, 3.70, 1.6, 1.06, 2.65, batter_top=0.92)
    brick.add_box(+1.75, -12.8, 3.70, 1.6, 1.06, 2.65, batter_top=0.92)
    timber.add_beveled_box(-1.7, -12.8, 2.30, 1.85, 1.18, 0.20, bevel_m=0.016)
    timber.add_beveled_box(+1.75, -12.8, 2.30, 1.85, 1.18, 0.20, bevel_m=0.016)

    # --- 5. Eastern Double-Walled Supply-Well Chamber (X in [+6.5 .. +11.9], Y in [-2.8 .. +3.6]) ---
    brick.add_box(+11.9, 0.0, ext_h * 0.5, 1.12, 25.8, ext_h, batter_top=0.88)
    brick.add_box(+9.1, +3.8, 2.1, 4.6, 0.48, 4.2)
    brick.add_box(+9.1, -3.4, 2.1, 4.6, 0.48, 4.2)
    brick.add_hollow_cylinder(+9.2, +0.2, -2.40, +0.82, r_inner=0.72, r_outer=1.02, segs=24)
    brick.add_hollow_cylinder(+9.2, +0.2, -0.20, +0.62, r_inner=1.08, r_outer=1.30, segs=24)
    gypsum.add_hollow_cylinder(+9.2, +0.2, +0.82, +0.88, r_inner=0.71, r_outer=1.04, segs=24)
    timber.add_box(+9.2, +0.2, +1.95, 0.16, 2.2, 0.16)
    timber.add_box(+9.2, -0.82, +1.35, 0.16, 0.16, 1.15)
    timber.add_box(+9.2, +1.22, +1.35, 0.16, 0.16, 1.15)
    brick.add_box(+6.1, +0.2, +0.08, 4.6, 0.56, 0.24)
    bitumen.add_box(+6.1, +0.2, +0.16, 4.5, 0.28, 0.12)
    pottery.add_hollow_cylinder(+8.0, +2.2, 0.0, 0.68, r_inner=0.16, r_outer=0.26, segs=16)
    pottery.add_hollow_cylinder(+10.4, -1.9, 0.0, 0.74, r_inner=0.18, r_outer=0.29, segs=16)

    # --- 6. Southwest Corbelled-Arch Brick Outlet Drain (X: -12.4 .. -3.9, Y = -5.1, Z: -2.40 .. -0.55) ---
    drain_y = -5.1
    drain_len = 8.4
    drain_cx = -8.1
    brick.add_box(drain_cx, drain_y, -2.47, drain_len, 1.72, 0.14)
    bitumen.add_box(drain_cx, drain_y, -2.39, drain_len, 0.80, 0.03)
    brick.add_box(drain_cx, drain_y - 0.62, -1.92, drain_len, 0.48, 0.96)
    brick.add_box(drain_cx, drain_y + 0.62, -1.92, drain_len, 0.48, 0.96)
    for c in range(5):
        inward = (c + 1) * 0.065
        cz = -1.38 + c * 0.13
        brick.add_box(drain_cx, drain_y - (0.56 - inward), cz, drain_len, 0.42, 0.13)
        brick.add_box(drain_cx, drain_y + (0.56 - inward), cz, drain_len, 0.42, 0.13)
    brick.add_box(drain_cx, drain_y, -0.72, drain_len, 0.96, 0.18)

    created = [
        o for o in [
            brick.finish(col),
            sandstone.finish(col),
            gypsum.finish(col),
            bitumen.finish(col),
            plaster.finish(col),
            timber.finish(col),
            pottery.finish(col),
            drapes.finish(col),
            water.finish(col),
        ]
        if o is not None
    ]

    out_usda = os.path.join(win_root, "assets", "ivc", "kits_usda", "hero_great_bath.usda")
    export_info = export_usda.export_kit_usda(
        created,
        win_usda_path=out_usda,
        max_tris_budget=35000,
        uv_cube_size_m=1.12,
        add_static_collider=True,
    )
    export_usda.frame_viewport_on_objects(created, azimuth_deg=-38.0, elevation_deg=36.0, distance_scale=1.42)
    return export_info
