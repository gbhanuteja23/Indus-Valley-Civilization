#!/usr/bin/env python3
"""Verification Gate 2 Audit: verify all exported Harappan .usda kits, triangle budgets, UVs & PBR textures."""

from __future__ import annotations

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
KITS_DIR = ROOT / "assets" / "ivc" / "kits_usda"
TEX_DIR = ROOT / "assets" / "ivc" / "textures"

EXPECTED_KITS: dict[str, int] = {
    "hero_great_bath.usda": 35000,
    "house_small_1f.usda": 3000,
    "house_courtyard_2f.usda": 3000,
    "house_merchant_2f.usda": 3000,
    "workshop_pottery.usda": 3000,
    "street_ns_main_9m.usda": 1800,
    "street_ew_lane_3m.usda": 1500,
    "drain_soak_pit.usda": 800,
    "citadel_wall_battered.usda": 1200,
    "citadel_bastion_tower.usda": 1000,
    "citadel_granary_hall.usda": 4000,
    "tree_pipal_harappan.usda": 1400,
    "tree_neem_harappan.usda": 1150,
    "tree_leaf_cluster_harappan.usda": 180,
    "lamp_hanging_harappan.usda": 900,
    "lamp_pedestal_harappan.usda": 1100,
    "bullock_cart_chassis.usda": 3400,
    "bullock_cart_wheel.usda": 800,
    "zebu_proxy.usda": 2800,
    "citizen_harappan.usda": 2600,
    "citizen_priest_elder.usda": 2600,
    "citizen_merchant.usda": 2600,
    "citizen_artisan.usda": 2600,
    "relic_pashupati_seal.usda": 2600,
}

EXPECTED_TEXTURES = [
    "kiln_brick_124_albedo.png",
    "kiln_brick_124_normal.png",
    "kiln_brick_124_roughness.png",
    "mud_plaster_alluvial_albedo.png",
    "bitumen_seal_albedo.png",
    "gypsum_mortar_albedo.png",
    "teak_timber_albedo.png",
    "terracotta_pottery_albedo.png",
    "steatite_carved_albedo.png",
    "sandstone_bleached_tiles_albedo.png",
    "sandstone_bleached_tiles_normal.png",
    "sandstone_bleached_tiles_roughness.png",
    "harappan_madder_cloth_albedo.png",
    "harappan_ochre_cloth_albedo.png",
    "bark_harappan_tree_albedo.png",
    "foliage_pipal_cards_albedo.png",
    "foliage_pipal_cards_normal.png",
    "foliage_pipal_cards_roughness.png",
    "foliage_neem_cards_albedo.png",
    "foliage_neem_cards_normal.png",
    "foliage_neem_cards_roughness.png",
    "pashupati_seal_albedo.png",
    "pashupati_seal_normal.png",
    "pashupati_seal_roughness.png",
]


def count_usda_triangles(text: str) -> int:
    total = 0
    for m in re.finditer(r"int\[\]\s+faceVertexCounts\s*=\s*\[([^\]]*)\]", text):
        nums = [int(x.strip()) for x in m.group(1).split(",") if x.strip()]
        total += sum(max(0, n - 2) for n in nums)
    return total


def main() -> int:
    failures: list[str] = []
    print("=== Verification Gate 2: Harappan .usda Kit & PBR Texture Audit ===")

    for tex in EXPECTED_TEXTURES:
        p = TEX_DIR / tex
        if not p.exists() or p.stat().st_size < 100:
            failures.append(f"Missing or empty texture: {p}")

    for fname, max_tris in EXPECTED_KITS.items():
        fpath = KITS_DIR / fname
        if not fpath.exists():
            failures.append(f"Missing .usda kit: {fpath}")
            continue
        txt = fpath.read_text(encoding="utf-8")
        tris = count_usda_triangles(txt)
        has_uv = ("primvars:st" in txt) or ("primvars:UVMap" in txt)
        has_mat = "UsdPreviewSurface" in txt
        # Verify applied unit scale (no unapplied non-unit mesh scales)
        scales = re.findall(r"float3\s+xformOp:scale\s*=\s*\(([^)]+)\)", txt)
        non_unit = []
        for s in scales:
            vals = [float(v.strip()) for v in s.split(",")]
            if any(abs(v - 1.0) > 1e-3 for v in vals):
                non_unit.append(vals)

        status = "PASS"
        if tris == 0 or tris > max_tris:
            failures.append(f"{fname}: triangle count {tris} outside (0, {max_tris}]")
            status = "FAIL"
        if not has_uv:
            failures.append(f"{fname}: missing primvars:st UVs")
            status = "FAIL"
        if not has_mat:
            failures.append(f"{fname}: missing UsdPreviewSurface material")
            status = "FAIL"
        if non_unit:
            failures.append(f"{fname}: non-unit unapplied xformOp:scale {non_unit}")
            status = "FAIL"

        print(f"  [{status}] {fname:<28} tris={tris:5d}/{max_tris:<5d} UVs={has_uv} scale=1.0")

    if failures:
        print("\nGATE 2 FAILED:")
        for f in failures:
            print("  -", f)
        return 1

    print(f"\n[PASS] All {len(EXPECTED_KITS)} .usda kits and {len(EXPECTED_TEXTURES)} PBR maps passed Gate 2!")
    return 0


if __name__ == "__main__":
    sys.exit(main())
