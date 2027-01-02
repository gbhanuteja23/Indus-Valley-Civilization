#!/usr/bin/env python3
"""Procedural Bipartite Mohenjo-daro City & Gravity-Drainage Assembler (Phase 3).

Generates:
  - `scenes/mohenjo_daro_v1.usda`: Canonical Y-up OpenUSD stage assembling:
      * Sindh alluvial floodplain + protective mud-brick flood bunds + distant Indus river channel
      * Raised Western Citadel mud-brick platform (+7.50 m) with battered brick revetment walls,
        rectangular bastion towers, eastern ceremonial bullock-cart ramp, Great Bath precinct,
        multi-bay ventilated Granary & Pillared Assembly Hall (strictly flat roofs, zero Kushan stupa),
        and sunlit Pashupati Steatite Seal inspection plinth
      * Orthogonal Eastern Lower Town grid: 3 main 9.0 m N-S avenues + Central East-West cross-avenue +
        8 shaded 3.0 m E-W residential lanes, 380+ hardware-instanced courtyard houses & pottery workshops,
        and gravity-sloped roadside covered brick drains + intersection sedimentation soak-pits
  - `scenes/mohenjo_daro_navgraph.json`: Exact street graph, bullock-cart routes, citizen schedule POIs,
    static block collider AABBs, and camera preset targets for Phase 4 simulation & Studio hotkeys.
"""

from __future__ import annotations

import json
import math
from pathlib import Path
import random

ROOT = Path(__file__).resolve().parents[2]
SCENES_DIR = ROOT / "scenes"
USDA_OUT = SCENES_DIR / "mohenjo_daro_v1.usda"
NAV_OUT = SCENES_DIR / "mohenjo_daro_navgraph.json"


def quat_y_wxyz(deg: float) -> tuple[float, float, float, float]:
    """USD quatf (w, x, y, z) for rotation around canonical +Y axis by `deg` degrees."""
    r = math.radians(deg) * 0.5
    return (math.cos(r), 0.0, math.sin(r), 0.0)


def quat_mul_wxyz(
    a: tuple[float, float, float, float],
    b: tuple[float, float, float, float],
) -> tuple[float, float, float, float]:
    aw, ax, ay, az = a
    bw, bx, by, bz = b
    return (
        aw * bw - ax * bx - ay * by - az * bz,
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
    )


def fmt_vec3(v: tuple[float, float, float]) -> str:
    return f"({v[0]:.3f}, {v[1]:.3f}, {v[2]:.3f})"


def fmt_quat(q: tuple[float, float, float, float]) -> str:
    return f"({q[0]:.5f}, {q[1]:.5f}, {q[2]:.5f}, {q[3]:.5f})"


def drain_grade_y(x: float, z: float) -> float:
    """Gentle continuous gravity drainage slope across Lower Town (~0.22% N->S & W->E toward perimeter outfalls)."""
    # Ranges smoothly from ~+0.55 m in NW Lower Town down to ~0.00 m at SE perimeter outfall culverts
    norm_x = max(0.0, min(1.0, (240.0 - x) / 270.0))
    norm_z = max(0.0, min(1.0, (210.0 - z) / 420.0))
    return round(0.28 * norm_x + 0.28 * norm_z, 3)


def build_floodplain_mesh_usda() -> str:
    """Low-poly graded Sindh alluvial plain + raised Western Citadel mound core + depressed eastern Indus river bed."""
    xs = [-480, -240, -196, -184, -125, -111, -66, -54, -22, 120, 260, 290, 315, 395, 420, 520]
    zs = [-480, -240, -150, -136, -55, -37, 0, +136, +150, +240, +480]

    def elev(x: float, z: float) -> float:
        # Western Citadel earthen/mud-brick platform core: X in [-184..-66], Z in [-136..+136] -> Y = +7.50 m
        if -185.0 <= x <= -65.0 and -137.0 <= z <= 137.0:
            return 7.50
        # Sloped Citadel talus skirt
        if -197.0 <= x <= -53.0 and -151.0 <= z <= 151.0:
            dx = max(0.0, -184.0 - x, x - (-66.0))
            dz = max(0.0, -136.0 - z, z - 136.0)
            d = max(dx, dz)
            return max(0.15, 7.50 * (1.0 - min(d / 13.0, 1.0)))
        # Depressed Indus river channel in the eastern floodplain (X in [315..395])
        if 310.0 <= x <= 400.0:
            return -2.20
        if 285.0 <= x < 310.0 or 400.0 < x <= 425.0:
            return 1.15  # Protective Harappan alluvial flood-control bund embankment!
        if -25.0 <= x <= 255.0 and -225.0 <= z <= 225.0:
            return drain_grade_y(x, z) - 0.04
        return -0.25

    pts = []
    uvs = []
    nx, nz = len(xs), len(zs)
    for iz, z in enumerate(zs):
        for ix, x in enumerate(xs):
            y = elev(float(x), float(z))
            pts.append(f"({x:.2f}, {y:.3f}, {z:.2f})")
            uvs.append(f"({x / 16.0:.3f}, {z / 16.0:.3f})")

    counts = []
    indices = []
    for iz in range(nz - 1):
        for ix in range(nx - 1):
            x_mid = 0.5 * (xs[ix] + xs[ix + 1])
            z_mid = 0.5 * (zs[iz] + zs[iz + 1])
            # Leave open excavation cut inside the Great Bath sunken tank basin (covered around rim by Great Bath deck)
            if -125.0 <= x_mid <= -111.0 and -55.0 <= z_mid <= -37.0:
                continue
            i00 = iz * nx + ix
            i10 = i00 + 1
            i11 = i00 + nx + 1
            i01 = i00 + nx
            counts.append("4")
            indices.extend([str(i00), str(i01), str(i11), str(i10)])

    return f"""    def Mesh "SindhFloodplainTerrain" (
        prepend apiSchemas = ["MaterialBindingAPI"]
    )
    {{
        rel material:binding = </World/Materials/AlluvialFloodplain>
        int[] faceVertexCounts = [{", ".join(counts)}]
        int[] faceVertexIndices = [{", ".join(indices)}]
        point3f[] points = [{", ".join(pts)}]
        texCoord2f[] primvars:st = [{", ".join(uvs)}] (
            interpolation = "vertex"
        )
    }}"""


def main() -> None:
    rng = random.Random(2500)  # Seeded Mature Harappan c. 2500 BCE deterministic layout
    SCENES_DIR.mkdir(parents=True, exist_ok=True)

    # Prototype table (index -> kit file)
    # 0..3: Residential & craft houses
    # 4..9: Streets, drains, soak pits, citadel walls/bastions
    proto_defs = [
        ("Proto_HouseSmall1F", "../assets/ivc/kits_usda/house_small_1f.usda"),           # 0 (8.4 x 10.2)
        ("Proto_HouseCourtyard2F", "../assets/ivc/kits_usda/house_courtyard_2f.usda"),   # 1 (11.8 x 13.6)
        ("Proto_HouseMerchant2F", "../assets/ivc/kits_usda/house_merchant_2f.usda"),     # 2 (14.0 x 15.8)
        ("Proto_WorkshopPottery", "../assets/ivc/kits_usda/workshop_pottery.usda"),      # 3 (10.4 x 12.0)
        ("Proto_StreetNS9m", "../assets/ivc/kits_usda/street_ns_main_9m.usda"),          # 4
        ("Proto_LaneEW3m", "../assets/ivc/kits_usda/street_ew_lane_3m.usda"),            # 5
        ("Proto_DrainSoakPit", "../assets/ivc/kits_usda/drain_soak_pit.usda"),           # 6
        ("Proto_CitadelWall", "../assets/ivc/kits_usda/citadel_wall_battered.usda"),     # 7
        ("Proto_CitadelBastion", "../assets/ivc/kits_usda/citadel_bastion_tower.usda"),  # 8
        ("Proto_TreePipal", "../assets/ivc/kits_usda/tree_pipal_harappan.usda"),         # 9  (Sacred Pipal tree w/ alpha leaf cards)
        ("Proto_TreeNeem", "../assets/ivc/kits_usda/tree_neem_harappan.usda"),           # 10 (Neem tree w/ alpha frond cards)
        ("Proto_TreeLeafCluster", "../assets/ivc/kits_usda/tree_leaf_cluster_harappan.usda"), # 11 (Alpha-cutout leaf cluster)
        ("Proto_LampHanging", "../assets/ivc/kits_usda/lamp_hanging_harappan.usda"),     # 12 (Hanging terracotta oil lamp)
        ("Proto_LampPedestal", "../assets/ivc/kits_usda/lamp_pedestal_harappan.usda"),   # 13 (Pedestal 4-spout oil lamp)
    ]

    house_instances: list[tuple[int, tuple[float, float, float], tuple[float, float, float, float], tuple[float, float, float]]] = []
    infra_instances: list[tuple[int, tuple[float, float, float], tuple[float, float, float, float], tuple[float, float, float]]] = []
    static_block_colliders: list[dict] = []
    courtyard_home_nodes: list[list[float]] = []

    # --- 1. Western Citadel Perimeter Revetment Walls & Bastion Towers (Y_base = 0.0 -> rises 7.6m+ around mound!) ---
    cit_x0, cit_x1 = -184.0, -66.0
    cit_z0, cit_z1 = -136.0, +136.0

    # West (-X) and East (+X, with ceremonial ramp gate gap at Z in [-8..+8]) battered revetment walls
    z_cur = cit_z0 + 6.0
    while z_cur <= cit_z1 - 6.0 + 1e-3:
        infra_instances.append((7, (cit_x0, 0.2, z_cur), quat_y_wxyz(0.0), (1.0, 1.15, 1.0)))
        if abs(z_cur) > 10.0:
            infra_instances.append((7, (cit_x1, 0.2, z_cur), quat_y_wxyz(180.0), (1.0, 1.15, 1.0)))
        z_cur += 12.0

    # North (-Z) and South (+Z) battered revetment walls
    x_cur = cit_x0 + 6.0
    while x_cur <= cit_x1 - 6.0 + 1e-3:
        infra_instances.append((7, (x_cur, 0.2, cit_z0), quat_y_wxyz(-90.0), (1.0, 1.15, 1.0)))
        infra_instances.append((7, (x_cur, 0.2, cit_z1), quat_y_wxyz(+90.0), (1.0, 1.15, 1.0)))
        x_cur += 12.0

    # Corner, mid-wall, and Eastern Gate flanking rectangular baked-brick bastion towers
    bastion_coords = [
        (cit_x0, cit_z0), (cit_x1, cit_z0), (cit_x0, cit_z1), (cit_x1, cit_z1),
        (cit_x0, -68.0), (cit_x0, 0.0), (cit_x0, +68.0),
        (cit_x1, -68.0), (cit_x1, +68.0),
        (-125.0, cit_z0), (-125.0, cit_z1),
        (cit_x1 + 1.2, -10.5), (cit_x1 + 1.2, +10.5),  # Twin Eastern Citadel Gate towers!
    ]
    for bx, bz in bastion_coords:
        infra_instances.append((8, (bx, 0.2, bz), quat_y_wxyz(0.0), (1.0, 1.12, 1.0)))

    # Citadel upper civic/residential college buildings around Great Bath & Granary (Y = +7.50 m, flat roofs only!)
    citadel_houses = [
        (2, (-92.0, 7.50, -48.0), 90.0),   # Priests/administrators college East of Great Bath
        (1, (-92.0, 7.50, -24.0), 0.0),
        (2, (-92.0, 7.50, +24.0), 180.0),
        (1, (-92.0, 7.50, +46.0), -90.0),
        (1, (-156.0, 7.50, -56.0), +90.0),
        (0, (-156.0, 7.50, -76.0), +90.0),
        (2, (-156.0, 7.50, +26.0), +90.0),
        (1, (-156.0, 7.50, +52.0), +90.0),
        (0, (-156.0, 7.50, +76.0), +90.0),
        (1, (-124.0, 7.50, -96.0), 0.0),
        (2, (-98.0, 7.50, -96.0), 0.0),
        (1, (-124.0, 7.50, +96.0), 180.0),
        (2, (-98.0, 7.50, +96.0), 180.0),
        (0, (-148.0, 7.50, +98.0), 180.0),
    ]
    for p_idx, pos, rot_deg in citadel_houses:
        house_instances.append((p_idx, pos, quat_y_wxyz(rot_deg), (1.0, 1.0, 1.0)))
        courtyard_home_nodes.append([pos[0], pos[1], pos[2] + 6.0])

    # --- 2. Eastern Lower Town Orthogonal Street & Gravity-Sloped Drainage Grid ---
    # 4 N-S 9.0 m Avenues: Western Boulevard (X=-18), First Street (X=+46), Second Street (X=+122), Third Street (X=+198)
    ns_avenues_x = [-18.0, +46.0, +122.0, +198.0]
    # E-W streets: Central East Avenue at Z=0.0 (9.0 m wide!) + 10 E-W 3.0 m residential lanes
    ew_lanes_z = [-192.0, -154.0, -116.0, -78.0, -40.0, +40.0, +78.0, +116.0, +154.0, +192.0]

    # Stitch continuous N-S 9.0 m street + twin covered brick drain segments along gravity slope
    for ax in ns_avenues_x:
        z_seg = -198.0
        while z_seg <= 198.0 + 1e-3:
            gy = drain_grade_y(ax, z_seg)
            infra_instances.append((4, (ax, gy, z_seg), quat_y_wxyz(0.0), (1.0, 1.0, 1.0)))
            z_seg += 12.0

    # Stitch Central East-West ceremonial & trade avenue (Z = 0.0, 9.0 m wide connecting Citadel Ramp to Indus Docks)
    x_seg = -12.0
    while x_seg <= 234.0 + 1e-3:
        if all(abs(x_seg - ax) > 5.5 for ax in ns_avenues_x):
            gy = drain_grade_y(x_seg, 0.0)
            infra_instances.append((4, (x_seg, gy, 0.0), quat_y_wxyz(90.0), (1.0, 1.0, 1.0)))
        x_seg += 12.0

    # Stitch E-W 3.0 m residential lanes with covered brick drains & removable inspection slabs
    for lz in ew_lanes_z:
        x_seg = -12.0
        while x_seg <= 234.0 + 1e-3:
            if all(abs(x_seg - ax) > 5.2 for ax in ns_avenues_x):
                gy = drain_grade_y(x_seg, lz)
                infra_instances.append((5, (x_seg, gy, lz), quat_y_wxyz(90.0), (1.0, 1.0, 1.0)))
            x_seg += 12.0

    # Place sedimentation brick soak-pits at every N-S avenue x E-W lane intersection!
    for ax in ns_avenues_x:
        for lz in [0.0, *ew_lanes_z]:
            gy = drain_grade_y(ax, lz)
            infra_instances.append((6, (ax + 4.2, gy, lz + 2.1), quat_y_wxyz(0.0), (1.0, 1.0, 1.0)))

    # --- 3. Populate 360+ Lower-Town Courtyard Houses & Pottery Workshops across 33 Urban Insulae ---
    # Footprints (width X, depth Z in canonical orientation):
    #   0: house_small_1f     (8.4 x 10.2)
    #   1: house_courtyard_2f (11.8 x 13.6)
    #   2: house_merchant_2f  (14.0 x 15.8)
    #   3: workshop_pottery   (10.4 x 12.0)
    kit_dims = {
        0: (8.6, 10.4),
        1: (12.0, 13.8),
        2: (14.2, 16.0),
        3: (10.6, 12.2),
    }

    x_bands = [
        (-11.5, +39.5),   # Block Column A (between Western Blvd & First Street)
        (+52.5, +115.5),  # Block Column B (between First Street & Second Street)
        (+128.5, +191.5), # Block Column C (between Second Street & Third Street)
        (+204.5, +246.5), # Block Column D (East of Third Street toward river bund)
    ]
    all_ew = sorted([0.0, *ew_lanes_z])
    z_bands = []
    for i in range(len(all_ew) - 1):
        z_lo = all_ew[i] + (5.8 if abs(all_ew[i]) < 1e-3 else 2.4)
        z_hi = all_ew[i + 1] - (5.8 if abs(all_ew[i + 1]) < 1e-3 else 2.4)
        if z_hi - z_lo >= 22.0:
            z_bands.append((z_lo, z_hi))

    for bx_idx, (x_min, x_max) in enumerate(x_bands):
        # Register one consolidated fast Jolt static block collider per urban insula so carts collide cleanly with block curbs
        for z_min, z_max in z_bands:
            mid_x = 0.5 * (x_min + x_max)
            mid_z = 0.5 * (z_min + z_max)
            gy_block = drain_grade_y(mid_x, mid_z)
            static_block_colliders.append({
                "center": [round(mid_x, 2), round(gy_block + 2.5, 2), round(mid_z, 2)],
                "half_extents": [round((x_max - x_min) * 0.5, 2), 2.8, round((z_max - z_min) * 0.5, 2)],
            })

            # Pack two back-to-back rows inside each block:
            #   North row faces -Z (North E-W lane -> rot 180 deg)
            #   South row faces +Z (South E-W lane -> rot 0 deg)
            band_d = z_max - z_min
            for row_idx, is_south_row in enumerate((False, True)):
                cursor_x = x_min + 0.4
                while cursor_x < x_max - 8.8:
                    rem_x = x_max - cursor_x
                    # Prefer larger 2F merchant houses near First Street & Central Avenue; pottery workshops on eastern Artisan quarter
                    if bx_idx == 3 and rng.random() < 0.45 and rem_x >= 11.0:
                        choice = 3
                    elif (bx_idx in (0, 1)) and rng.random() < 0.34 and rem_x >= 14.6 and band_d >= 31.0:
                        choice = 2
                    elif rng.random() < 0.48 and rem_x >= 12.4 and band_d >= 27.5:
                        choice = 1
                    else:
                        choice = 0

                    kw, kd = kit_dims[choice]
                    if cursor_x + kw > x_max + 0.2:
                        choice = 0
                        kw, kd = kit_dims[0]
                        if cursor_x + kw > x_max + 0.2:
                            break

                    px = cursor_x + kw * 0.5
                    if is_south_row:
                        pz = z_max - kd * 0.5
                        rot_deg = 0.0    # Doorway & drain chute face +Z onto South lane!
                        lane_z = z_max + 1.5
                    else:
                        pz = z_min + kd * 0.5
                        rot_deg = 180.0  # Doorway & drain chute face -Z onto North lane!
                        lane_z = z_min - 1.5

                    # Corner buildings fronting N-S 9.0 m avenues turn 90/-90 deg to face the main avenue!
                    if cursor_x <= x_min + 0.6 and kw <= kd + 0.5:
                        rot_deg = -90.0  # Faces -X onto adjacent N-S avenue
                    elif cursor_x + kw >= x_max - 1.2 and kw <= kd + 0.5:
                        rot_deg = +90.0  # Faces +X onto adjacent N-S avenue

                    gy = drain_grade_y(px, pz)
                    sc_y = round(rng.uniform(0.95, 1.06), 3)
                    house_instances.append((choice, (px, gy, pz), quat_y_wxyz(rot_deg), (1.0, sc_y, 1.0)))
                    courtyard_home_nodes.append([round(px, 2), round(gy, 2), round(lane_z, 2)])

                    cursor_x += kw + rng.uniform(0.35, 0.85)

    # --- 3.5. Indigenous Harappan Flora via UsdGeomPointInstancer (Pipal & Neem + Instanced Leaf-Crown Clusters) ---
    flora_instances: list[tuple[int, tuple[float, float, float], tuple[float, float, float, float], tuple[float, float, float]]] = []
    tree_colliders: list[dict] = []

    def _add_instanced_tree(is_pipal: bool, tx: float, ty: float, tz: float, yaw_deg: float, scale_u: float) -> None:
        proto_id = 9 if is_pipal else 10
        flora_instances.append((proto_id, (tx, ty, tz), quat_y_wxyz(yaw_deg), (scale_u, scale_u, scale_u)))
        tree_colliders.append({"pos": [round(tx, 2), round(ty, 2), round(tz, 2)], "radius": round(0.48 * scale_u, 2)})
        # Add 2 supplemental UsdGeomPointInstancer leaf-crown clusters per Pipal tree for lush low-poly canopy depth!
        if is_pipal:
            rad = math.radians(yaw_deg)
            for ang_off, h_off, l_sc in ((0.65, 5.15, 0.92), (-2.15, 4.95, 0.86)):
                lx = tx + math.cos(rad + ang_off) * 1.45 * scale_u
                lz = tz + math.sin(rad + ang_off) * 1.45 * scale_u
                ly = ty + h_off * scale_u
                flora_instances.append((
                    11,
                    (lx, ly, lz),
                    quat_y_wxyz(yaw_deg + math.degrees(ang_off)),
                    (l_sc * scale_u, l_sc * scale_u, l_sc * scale_u),
                ))

    # 1. Outer Western Boulevard (X = -23.8) & Eastern Third Street (X = +203.8) roadside shade trees
    #    Matches exact Jolt `tree_obstacles_` coordinates in `IvcMohenjoDaroEnv::build_static_city_colliders()`!
    tz_road = -172.0
    t_counter = 0
    while tz_road <= 172.0 + 1e-3:
        if abs(tz_road) >= 10.5:
            gy_w = drain_grade_y(-23.8, tz_road)
            gy_e = drain_grade_y(203.8, tz_road)
            _add_instanced_tree(t_counter % 2 == 0, -23.8, gy_w, tz_road, (t_counter * 67.0) % 360.0, 0.94 + 0.12 * (t_counter % 3))
            _add_instanced_tree(t_counter % 2 == 1, 203.8, gy_e, tz_road, (t_counter * 113.0) % 360.0, 0.92 + 0.10 * ((t_counter + 1) % 3))
            t_counter += 1
        tz_road += 22.0

    # 2. Shade trees beside public street wells, Citadel Ramp forecourt, Great Bath courtyard & Granary plaza
    landmark_trees = [
        (True,  -103.5, 7.52, -62.5, 0.98),  # Great Bath North Forecourt sacred Pipal
        (False, -132.5, 7.52, -57.5, 0.95),  # Great Bath West Precinct Neem
        (True,  -104.0, 7.52, -29.5, 0.92),  # Great Bath South Portal Pipal
        (True,  -138.0, 7.50, -16.0, 1.04),  # Citadel Granary Plaza Pipal
        (False,  -74.0, 7.50, -15.5, 0.94),  # Citadel East Gate Inside North Neem
        (False,  -74.0, 7.50, +15.5, 0.96),  # Citadel East Gate Inside South Neem
        (True,   -24.5, drain_grade_y(-24.5, -13.0), -13.0, 1.02),  # Citadel Ramp Plaza North Pipal
        (True,   -24.5, drain_grade_y(-24.5, +13.0), +13.0, 1.00),  # Citadel Ramp Plaza South Pipal
        (False,   40.6, drain_grade_y(40.6, -74.5), -74.5, 0.92),   # First Street North Well Neem
        (True,    51.4, drain_grade_y(51.4, +74.5), +74.5, 0.94),   # First Street South Well Pipal
        (False,   40.6, drain_grade_y(40.6,  -8.5),  -8.5, 0.90),   # First Street Central Bazaar NW Neem
        (True,    51.4, drain_grade_y(51.4,  +8.5),  +8.5, 0.95),   # First Street Central Bazaar SE Pipal
        (False,  116.6, drain_grade_y(116.6, -36.5), -36.5, 0.92),  # Second Street Merchant Well Neem
        (True,   127.4, drain_grade_y(127.4, +112.5), +112.5, 0.96),# Second Street South Well Pipal
        (False,  127.4, drain_grade_y(127.4,  -8.5),  -8.5, 0.90),  # Second Street Central Crossroads Neem
        (False,  192.6, drain_grade_y(192.6, -74.5), -74.5, 0.92),  # Third Street Potter's Well Neem
    ]
    for idx_lt, (is_pip, lx, ly, lz, lsc) in enumerate(landmark_trees):
        _add_instanced_tree(is_pip, lx, ly, lz, (idx_lt * 83.0) % 360.0, lsc)

    # 3. Domestic Neem courtyard trees rising gently inside larger 2-story Merchant & Courtyard homes
    for idx_h, (h_proto, h_pos, _, _) in enumerate(house_instances):
        if h_proto in (1, 2) and (idx_h % 4 == 0):
            _add_instanced_tree(False, h_pos[0] + 0.4, h_pos[1], h_pos[2] - 0.3, (idx_h * 57.0) % 360.0, 0.76)

    # --- 3.6. 12 Physical Mature Harappan Hanging & Pedestal Terracotta Oil Lamps (exact 1:1 night light sources!) ---
    # 6 Hanging terracotta oil lamps suspended directly from the Great Bath teak architrave beams (beam Y = 11.68 m, flame Y = 9.80 m!)
    hanging_lamps = [
        (-124.3, 9.80, -53.4,  15.0),
        (-111.7, 9.80, -53.4, 105.0),
        (-124.3, 9.80, -46.0,  45.0),
        (-111.7, 9.80, -46.0, 135.0),
        (-124.3, 9.80, -38.6,  75.0),
        (-111.7, 9.80, -38.6, 165.0),
    ]
    for lx, ly, lz, lyaw in hanging_lamps:
        infra_instances.append((12, (lx, ly, lz), quat_y_wxyz(lyaw), (1.0, 1.0, 1.0)))

    # 6 Baked-brick pedestal 4-spout terracotta lamps at Citadel East Gate bastions, Ramp foot & First Street bazaar!
    # (Pedestal flame height is base_Y + 1.68 m -> exact match to kLampPositions[6..11] in pbr_preview.frag & pathtrace.comp!)
    pedestal_lamps = [
        (-64.8, 8.04, -9.8,   0.0),                        # Citadel East Gate North bastion top
        (-64.8, 8.04, +9.8,  90.0),                        # Citadel East Gate South bastion top
        (-22.2, drain_grade_y(-22.2, -4.8), -4.8,  45.0),  # Citadel Ramp Foot North plaza
        (-22.2, drain_grade_y(-22.2, +4.8), +4.8, 135.0),  # Citadel Ramp Foot South plaza
        ( 41.6, drain_grade_y( 41.6, -4.8), -4.8,  30.0),  # First Street x Central Ave NW bazaar
        ( 50.4, drain_grade_y( 50.4, +4.8), +4.8, 120.0),  # First Street x Central Ave SE bazaar
    ]
    for lx, ly, lz, lyaw in pedestal_lamps:
        infra_instances.append((13, (lx, ly, lz), quat_y_wxyz(lyaw), (1.0, 1.0, 1.0)))

    all_instances = house_instances + infra_instances + flora_instances

    proto_blocks = []
    for p_name, p_rel in proto_defs:
        proto_blocks.append(
            f"""        def Xform "{p_name}" (
            prepend references = @{p_rel}@
        )
        {{
        }}"""
        )

    proto_rel_list = ", ".join(f"</World/Prototypes/{name}>" for name, _ in proto_defs)
    p_indices_str = ", ".join(str(item[0]) for item in all_instances)
    p_pos_str = ", ".join(fmt_vec3(item[1]) for item in all_instances)
    p_quat_str = ", ".join(fmt_quat(item[2]) for item in all_instances)
    p_scale_str = ", ".join(fmt_vec3(item[3]) for item in all_instances)

    # Pashupati Seal tilted 28 deg around X on top of sunlit brick carver's plinth outside Great Bath eastern colonnade
    r_tilt = math.radians(28.0) * 0.5
    q_seal = quat_mul_wxyz(quat_y_wxyz(22.0), (math.cos(r_tilt), math.sin(r_tilt), 0.0, 0.0))

    # Eastern Citadel Brick Access Ramp: climbs flush from (-23.6, 0.22, 0.0) up to (-66.8, 7.52, 0.0) -> dx=43.2m, dy=7.30m
    ramp_angle_deg = math.degrees(math.atan2(7.30, 43.2))
    rz = math.radians(-ramp_angle_deg) * 0.5
    q_ramp = (math.cos(rz), 0.0, 0.0, math.sin(rz))

    # Dynamic Agents (/World/DynamicAgents/{Cart_00..13, Wheel_00..27, Zebu_00..13, Citizen_000..219})
    # Driven at 60 Hz in Studio (--scene ivc_live) by Jolt IvcMohenjoDaroEnv + ONNX Policy or Python UDP StateBridge!
    cart_slots = [
        (46.0, -135.0, 0.0), (46.0, -65.0, 0.0), (122.0, -45.0, 180.0), (122.0, -115.0, 180.0),
        (46.0, 135.0, 180.0), (46.0, 70.0, 180.0), (-18.0, 55.0, 0.0), (-18.0, 125.0, 0.0),
        (122.0, 125.0, 180.0), (122.0, 60.0, 180.0), (198.0, 75.0, 0.0),
        (-18.0, -120.0, 0.0), (-18.0, -55.0, 0.0), (198.0, -85.0, 180.0),
    ]
    dynamic_prims = []
    for ci, (cx, cz, cyaw) in enumerate(cart_slots):
        gy = drain_grade_y(cx, cz)
        q_vis = quat_y_wxyz(cyaw + 180.0)
        rad = math.radians(cyaw)
        rx, rz_right = math.cos(rad), -math.sin(rad)
        fx, fz = math.sin(rad), math.cos(rad)

        dynamic_prims.append(
            f"""        def Xform "Cart_{ci:02d}" (
            prepend references = @../assets/ivc/kits_usda/bullock_cart_chassis.usda@
        )
        {{
            double3 xformOp:translate = ({cx:.3f}, {gy + 0.61:.3f}, {cz:.3f})
            quatf xformOp:orient = {fmt_quat(q_vis)}
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}"""
        )
        for wi, sgn in enumerate((-1.0, +1.0)):
            wx = cx + rx * (sgn * 0.76)
            wz = cz + rz_right * (sgn * 0.76)
            dynamic_prims.append(
                f"""        def Xform "Wheel_{ci * 2 + wi:02d}" (
            prepend references = @../assets/ivc/kits_usda/bullock_cart_wheel.usda@
        )
        {{
            double3 xformOp:translate = ({wx:.3f}, {gy + 0.53:.3f}, {wz:.3f})
            quatf xformOp:orient = {fmt_quat(q_vis)}
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}"""
            )
        zx = cx + fx * 2.45
        zz = cz + fz * 2.45
        dynamic_prims.append(
            f"""        def Xform "Zebu_{ci:02d}" (
            prepend references = @../assets/ivc/kits_usda/zebu_proxy.usda@
        )
        {{
            double3 xformOp:translate = ({zx:.3f}, {gy:.3f}, {zz:.3f})
            quatf xformOp:orient = {fmt_quat(q_vis)}
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}"""
        )

    citizen_archetype_kits = [
        "../assets/ivc/kits_usda/citizen_priest_elder.usda",
        "../assets/ivc/kits_usda/citizen_merchant.usda",
        "../assets/ivc/kits_usda/citizen_artisan.usda",
    ]
    for pi in range(220):
        ax = ns_avenues_x[pi % len(ns_avenues_x)] + rng.uniform(-2.9, 2.9)
        pz = rng.uniform(-180.0, 180.0)
        py = drain_grade_y(ax, pz)
        if pi < 28:
            # Citizens gathered around the Great Bath Precinct on the Western Citadel
            ax = -118.0 + rng.uniform(-14.0, 16.0)
            pz = -46.0 + rng.uniform(-18.0, -14.0) if pi % 2 == 0 else -46.0 + rng.uniform(14.0, 18.0)
            py = 7.52
        pyaw = rng.uniform(0.0, 360.0)
        cit_kit = citizen_archetype_kits[0] if (pi < 18 and pi % 2 == 0) else citizen_archetype_kits[pi % 3]
        dynamic_prims.append(
            f"""        def Xform "Citizen_{pi:03d}" (
            prepend references = @{cit_kit}@
        )
        {{
            double3 xformOp:translate = ({ax:.3f}, {py:.3f}, {pz:.3f})
            quatf xformOp:orient = {fmt_quat(quat_y_wxyz(pyaw))}
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}"""
        )

    # Interactive Playable Harappan Avatars (Hotkey [5], selectable Priest-King / Merchant / Artisan archetypes!)
    player_start_x, player_start_z = 44.2, -26.0
    player_start_y = drain_grade_y(player_start_x, player_start_z)
    for ai, cit_kit in enumerate(citizen_archetype_kits):
        dynamic_prims.append(
            f"""        def Xform "PlayerAvatar_{ai}" (
            prepend references = @{cit_kit}@
        )
        {{
            double3 xformOp:translate = ({player_start_x:.3f}, {player_start_y:.3f}, {player_start_z:.3f})
            quatf xformOp:orient = {fmt_quat(quat_y_wxyz(0.0))}
            float3 xformOp:scale = (1.04, 1.04, 1.04)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}"""
        )

    usda_content = f"""#usda 1.0
(
    defaultPrim = "World"
    doc = "Mohenjo-daro Mature Harappan Simulation Stage v1.0 (c. 2500 BCE)"
    metersPerUnit = 1.0
    upAxis = "Y"
)

def Xform "World"
{{
    def PhysicsScene "PhysicsScene"
    {{
    }}

    def Scope "Materials"
    {{
        def Material "AlluvialFloodplain" (
            prepend apiSchemas = ["PhysicsMaterialAPI"]
        )
        {{
            float physics:staticFriction = 0.72
            float physics:dynamicFriction = 0.62
            float physics:restitution = 0.04
            token outputs:surface.connect = </World/Materials/AlluvialFloodplain/PreviewSurface.outputs:surface>

            def Shader "PreviewSurface"
            {{
                uniform token info:id = "UsdPreviewSurface"
                color3f inputs:diffuseColor.connect = </World/Materials/AlluvialFloodplain/Tex_Albedo.outputs:rgb>
                normal3f inputs:normal.connect = </World/Materials/AlluvialFloodplain/Tex_Normal.outputs:rgb>
                float inputs:roughness = 0.92
                float inputs:metallic = 0.0
                float inputs:ior = 1.48
                float inputs:opacity = 1.0
                token outputs:surface
            }}

            def Shader "Tex_Albedo"
            {{
                uniform token info:id = "UsdUVTexture"
                asset inputs:file = @../assets/ivc/textures/mud_plaster_alluvial_albedo.png@
                float3 outputs:rgb
            }}

            def Shader "Tex_Normal"
            {{
                uniform token info:id = "UsdUVTexture"
                asset inputs:file = @../assets/ivc/textures/mud_plaster_alluvial_normal.png@
                float3 outputs:rgb
            }}
        }}

        def Material "CitadelBrickRamp" (
            prepend apiSchemas = ["PhysicsMaterialAPI"]
        )
        {{
            float physics:staticFriction = 0.75
            float physics:dynamicFriction = 0.65
            float physics:restitution = 0.04
            token outputs:surface.connect = </World/Materials/CitadelBrickRamp/PreviewSurface.outputs:surface>

            def Shader "PreviewSurface"
            {{
                uniform token info:id = "UsdPreviewSurface"
                color3f inputs:diffuseColor.connect = </World/Materials/CitadelBrickRamp/Tex_Albedo.outputs:rgb>
                normal3f inputs:normal.connect = </World/Materials/CitadelBrickRamp/Tex_Normal.outputs:rgb>
                float inputs:roughness = 0.86
                float inputs:metallic = 0.0
                float inputs:ior = 1.52
                float inputs:opacity = 1.0
                token outputs:surface
            }}

            def Shader "Tex_Albedo"
            {{
                uniform token info:id = "UsdUVTexture"
                asset inputs:file = @../assets/ivc/textures/kiln_brick_124_albedo.png@
                float3 outputs:rgb
            }}

            def Shader "Tex_Normal"
            {{
                uniform token info:id = "UsdUVTexture"
                asset inputs:file = @../assets/ivc/textures/kiln_brick_124_normal.png@
                float3 outputs:rgb
            }}
        }}

        def Material "ShallowWater_IndusRiver"
        {{
            token outputs:surface.connect = </World/Materials/ShallowWater_IndusRiver/PreviewSurface.outputs:surface>
            def Shader "PreviewSurface"
            {{
                uniform token info:id = "UsdPreviewSurface"
                color3f inputs:diffuseColor = (0.28, 0.48, 0.42)
                float inputs:roughness = 0.05
                float inputs:metallic = 0.0
                float inputs:ior = 1.333
                float inputs:opacity = 0.12
                float inputs:absorptionDensity = 1.10
                bool inputs:shallowWater = 1
                token outputs:surface
            }}
        }}
    }}

{build_floodplain_mesh_usda()}

    def Cube "IndusRiverChannelWater" (
        prepend apiSchemas = ["MaterialBindingAPI"]
    )
    {{
        double size = 2.0
        rel material:binding = </World/Materials/ShallowWater_IndusRiver>
        double3 xformOp:translate = (355.0, -0.65, 0.0)
        quatf xformOp:orient = (1.0, 0.0, 0.0, 0.0)
        float3 xformOp:scale = (44.0, 0.05, 470.0)
        uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
    }}

    def Xform "WesternCitadel"
    {{
        def Cube "EasternCeremonialRamp" (
            prepend apiSchemas = ["MaterialBindingAPI", "PhysicsCollisionAPI"]
        )
        {{
            double size = 2.0
            bool physics:collisionEnabled = true
            rel material:binding = </World/Materials/CitadelBrickRamp>
            rel material:binding:physics = </World/Materials/CitadelBrickRamp>
            double3 xformOp:translate = (-45.2, 3.52, 0.0)
            quatf xformOp:orient = {fmt_quat(q_ramp)}
            float3 xformOp:scale = (21.6, 0.42, 4.6)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}

        def Xform "Hero_GreatBath" (
            prepend references = @../assets/ivc/kits_usda/hero_great_bath.usda@
        )
        {{
            double3 xformOp:translate = (-118.0, 7.52, -46.0)
            quatf xformOp:orient = (1.0, 0.0, 0.0, 0.0)
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}

        def Xform "Citadel_GranaryWarehouse" (
            prepend references = @../assets/ivc/kits_usda/citadel_granary_hall.usda@
        )
        {{
            double3 xformOp:translate = (-154.0, 7.50, -34.0)
            quatf xformOp:orient = (0.70711, 0.0, 0.70711, 0.0)
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}

        def Xform "Citadel_PillaredAssemblyHall" (
            prepend references = @../assets/ivc/kits_usda/citadel_granary_hall.usda@
        )
        {{
            double3 xformOp:translate = (-122.0, 7.50, 56.0)
            quatf xformOp:orient = (1.0, 0.0, 0.0, 0.0)
            float3 xformOp:scale = (1.05, 0.92, 1.10)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}

        def Cube "SealInspectionPlinth" (
            prepend apiSchemas = ["MaterialBindingAPI", "PhysicsCollisionAPI"]
        )
        {{
            double size = 2.0
            bool physics:collisionEnabled = true
            rel material:binding = </World/Materials/CitadelBrickRamp>
            double3 xformOp:translate = (-101.5, 8.02, -46.0)
            quatf xformOp:orient = (1.0, 0.0, 0.0, 0.0)
            float3 xformOp:scale = (0.38, 0.52, 0.38)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}

        def Xform "Relic_Pashupati_Seal_Display" (
            prepend references = @../assets/ivc/kits_usda/relic_pashupati_seal.usda@
        )
        {{
            double3 xformOp:translate = (-101.5, 8.555, -46.0)
            quatf xformOp:orient = {fmt_quat(q_seal)}
            float3 xformOp:scale = (1.0, 1.0, 1.0)
            uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
        }}
    }}

    def Scope "Prototypes"
    {{
{chr(10).join(proto_blocks)}
    }}

    def PointInstancer "MohenjoDaroUrbanInstancer"
    {{
        rel prototypes = [{proto_rel_list}]
        int[] protoIndices = [{p_indices_str}]
        point3f[] positions = [{p_pos_str}]
        quatf[] orientations = [{p_quat_str}]
        float3[] scales = [{p_scale_str}]
    }}

    def Xform "DynamicAgents"
    {{
{chr(10).join(dynamic_prims)}
    }}
}}
"""
    USDA_OUT.write_text(usda_content, encoding="utf-8")

    # Export navigation & physics graph for Phase 4 Jolt bullock carts, 220+ citizens & Studio camera hotkeys
    nav_data = {
        "city_name": "Mohenjo-daro (Mature Harappan c. 2500 BCE)",
        "latitude_deg": 27.3242,
        "house_instance_count": len(house_instances),
        "infra_instance_count": len(infra_instances),
        "flora_instance_count": len(flora_instances),
        "total_point_instances": len(all_instances),
        "ns_avenues_x": ns_avenues_x,
        "ew_lanes_z": [0.0, *ew_lanes_z],
        "static_block_colliders": static_block_colliders,
        "tree_colliders": tree_colliders,
        "cart_routes": [
            # Route 0: First Street North <-> Central Avenue <-> Second Street North Loop
            [[46.0, 0.3, -158.0], [46.0, 0.3, 0.0], [122.0, 0.2, 0.0], [122.0, 0.2, -158.0], [122.0, 0.2, 0.0], [46.0, 0.3, 0.0]],
            # Route 1: First Street South <-> Central Avenue <-> Western Blvd Citadel Ramp Plaza Loop
            [[46.0, 0.3, 158.0], [46.0, 0.3, 0.0], [-18.0, 0.4, 0.0], [-18.0, 0.4, 158.0], [-18.0, 0.4, 0.0], [46.0, 0.3, 0.0]],
            # Route 2: Second Street South <-> Central Avenue <-> Third Street Pottery Quarter Loop
            [[122.0, 0.2, 156.0], [122.0, 0.2, 0.0], [198.0, 0.2, 0.0], [198.0, 0.2, 156.0], [198.0, 0.2, 0.0], [122.0, 0.2, 0.0]],
            # Route 3: Western Blvd North <-> Central Avenue <-> Third Street North Loop
            [[-18.0, 0.4, -156.0], [-18.0, 0.4, 0.0], [198.0, 0.2, 0.0], [198.0, 0.2, -156.0], [198.0, 0.2, 0.0], [-18.0, 0.4, 0.0]],
        ],
        "poi_wells_and_bath": [
            [-104.0, 7.55, -46.0],  # Great Bath Precinct Courtyard
            [-118.0, 7.55, -62.0],  # Great Bath North Forecourt
            [-18.0, 0.45, -40.0],   # Western Boulevard Public Well
            [46.0, 0.35, -78.0],    # First Street North Well
            [46.0, 0.25, +78.0],    # First Street South Well
            [122.0, 0.25, -40.0],   # Second Street Merchant Well
            [122.0, 0.18, +116.0],  # Second Street South Well
            [198.0, 0.15, -78.0],   # Third Street Potter's Well
        ],
        "poi_markets_and_workshops": [
            [-18.0, 0.40, 0.0],     # Citadel Ramp Trade Plaza
            [46.0, 0.30, 0.0],      # First Street Crossroads Market
            [122.0, 0.22, 0.0],     # Second Street Crossroads Market
            [198.0, 0.15, 0.0],     # Eastern Artisan Market
            [-138.0, 7.50, -34.0],  # Citadel Granary Loading Forecourt
            [198.0, 0.18, +78.0],   # Pottery Kiln Quarter
            [46.0, 0.32, -116.0],   # Northern Bead & Seal Bazaar
            [122.0, 0.20, +78.0],   # Cotton & Copper Merchant Row
        ],
        "courtyard_homes": courtyard_home_nodes[:240],
        "camera_presets": {
            "1_citadel_lowertown_freefly": {
                "eye": [-28.0, 54.0, 138.0],
                "target": [-34.0, 5.0, -18.0],
                "fov_deg": 48.0,
                "mode": "RasterPBR",
                "lock_camera": False,
            },
            "2_street_level_citizen_walk": {
                "eye": [43.2, 2.05, -44.0],
                "target": [46.2, 1.65, -72.0],
                "fov_deg": 52.0,
                "mode": "RasterPBR",
                "lock_camera": False,
            },
            "3_great_bath_pathtraced_photomode": {
                "eye": [-116.2, 10.35, -38.2],
                "target": [-118.3, 6.45, -47.2],
                "fov_deg": 48.0,
                "mode": "PathTraced",
                "lock_camera": True,
            },
            "4_pashupati_seal_inspector": {
                "eye": [-101.483, 8.631, -45.957],
                "target": [-101.500, 8.558, -46.000],
                "fov_deg": 34.0,
                "mode": "PathTraced",
                "lock_camera": True,
            },
            "5_playable_harappan_avatar": {
                "spawn": [44.2, round(player_start_y, 3), -26.0],
                "yaw_deg": 180.0,
                "fov_deg": 54.0,
                "mode": "RasterPBR",
                "lock_camera": False,
            },
        },
    }
    NAV_OUT.write_text(json.dumps(nav_data, indent=2), encoding="utf-8")

    print(
        f"Generated {USDA_OUT} ({USDA_OUT.stat().st_size / 1024:.1f} KB): "
        f"{len(house_instances)} buildings + {len(infra_instances)} street/drain/citadel modules "
        f"= {len(all_instances)} hardware-instanced urban placements."
    )


if __name__ == "__main__":
    main()
