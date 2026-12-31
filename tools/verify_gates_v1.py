#!/usr/bin/env python3
"""End-to-End Verification Gate 3 & Gate 4 Benchmark + 512-SPP Milestone Renderer.

Measures:
  1. Stage load latency (< 3.0 s target) for `scenes/mohenjo_daro_v1.usda`
  2. Hardware OpenGL 4.6 `RasterPBR` steady-state FPS (> 60 FPS target) with live Jolt carts,
     ONNX Harappan logistics policy, and 220 citizens
  3. GPU VRAM footprint via `nvidia-smi` (< 4,096 MB target)
  4. High-resolution 1600x900 renders of all 4 Camera & Path-Traced Photomode Presets (512 SPP for Presets 3 & 4)
  5. Upstream `/mnt/d/1-Projects/0-RealityTransformer` zero-modification check
"""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import struct
import subprocess
import time
import zlib

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build" / "bin" / "RealityTransformer"
OUT_DIR = ROOT / "build" / "v1_renders"
REPORT_OUT = ROOT / "build" / "gate3_gate4_gpu_report.json"


def ppm_to_png(ppm_path: Path, png_path: Path) -> None:
    data = ppm_path.read_bytes()
    idx = 0
    tokens: list[str] = []
    while len(tokens) < 4:
        while data[idx : idx + 1] in (b" ", b"\t", b"\r", b"\n"):
            idx += 1
        if data[idx : idx + 1] == b"#":
            while data[idx : idx + 1] != b"\n":
                idx += 1
            continue
        start = idx
        while data[idx : idx + 1] not in (b" ", b"\t", b"\r", b"\n"):
            idx += 1
        tokens.append(data[start:idx].decode("ascii"))
    idx += 1
    w, h = int(tokens[1]), int(tokens[2])
    rgb = data[idx : idx + w * h * 3]
    stride = w * 3
    raw = b"".join(b"\x00" + rgb[y * stride : (y + 1) * stride] for y in range(h))

    def chunk(tag: bytes, body: bytes) -> bytes:
        return (
            struct.pack(">I", len(body))
            + tag
            + body
            + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
        )

    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 6))
        + chunk(b"IEND", b"")
    )
    png_path.write_bytes(png)


def query_nvidia_vram() -> dict:
    try:
        res = subprocess.run(
            [
                "nvidia-smi",
                "--query-gpu=name,memory.used,memory.total",
                "--format=csv,noheader,nounits",
            ],
            capture_output=True,
            text=True,
            check=True,
            timeout=5.0,
        )
        line = res.stdout.strip().splitlines()[0]
        parts = [p.strip() for p in line.split(",")]
        return {
            "gpu_name": parts[0],
            "vram_used_mb": float(parts[1]),
            "vram_total_mb": float(parts[2]),
        }
    except Exception as exc:
        return {"gpu_name": "unknown", "vram_used_mb": -1.0, "error": str(exc)}


def run_studio_cmd(args: list[str], env: dict[str, str]) -> tuple[float, str]:
    cmd = [str(BIN), *args]
    if not os.environ.get("DISPLAY"):
        cmd = ["xvfb-run", "-a", "-s", "-screen 0 1600x900x24", *cmd]
    t0 = time.perf_counter()
    proc = subprocess.run(cmd, cwd=str(ROOT), env=env, capture_output=True, text=True, check=True)
    dt = time.perf_counter() - t0
    return dt, proc.stdout + "\n" + proc.stderr


def parse_stage_log(log_text: str) -> dict:
    renderer_m = re.search(r"Renderer:\s*([^|]+)\|", log_text)
    load_m = re.search(
        r"Loaded OpenUSD stage .*?\((\d+) authored prims, (\d+) unique GPU meshes, "
        r"(\d+) scene entities, (\d+) static colliders in ([0-9.]+) ms\)",
        log_text,
    )
    onnx_loaded = "Loaded Harappan ONNX logistics policy" in log_text
    out: dict = {
        "gl_renderer": renderer_m.group(1).strip() if renderer_m else "unknown",
        "onnx_policy_loaded": onnx_loaded,
    }
    if load_m:
        out.update(
            {
                "authored_prims": int(load_m.group(1)),
                "unique_gpu_meshes": int(load_m.group(2)),
                "scene_entities": int(load_m.group(3)),
                "static_colliders": int(load_m.group(4)),
                "stage_load_ms": round(float(load_m.group(5)), 2),
            }
        )
    return out


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.setdefault("MESA_D3D12_DEFAULT_ADAPTER_NAME", "NVIDIA")

    vram_before = query_nvidia_vram()

    # 1. Measure 0-frame startup/load baseline vs 300-frame live RasterPBR run to isolate pure render+physics FPS
    dt_0, log_0 = run_studio_cmd(
        ["--headless", "--scene", "ivc_live", "--preset", "1", "--width", "1280", "--height", "720", "--frames", "1"],
        env,
    )
    n_bench_frames = 300
    dt_300, log_300 = run_studio_cmd(
        [
            "--headless",
            "--scene",
            "ivc_live",
            "--preset",
            "1",
            "--width",
            "1280",
            "--height",
            "720",
            "--frames",
            str(n_bench_frames),
        ],
        env,
    )
    vram_after = query_nvidia_vram()

    parsed = parse_stage_log(log_300)
    pure_loop_sec = max(dt_300 - dt_0, 0.05)
    steady_fps = round((n_bench_frames - 1) / pure_loop_sec, 2)

    # 2. Render all 4 1600x900 milestone presets (Presets 3 & 4 at 512 SPP compute path-traced!)
    presets = [
        (
            "preset1_citadel_lowertown",
            ["--headless", "--scene", "ivc_live", "--preset", "1", "--solar-hour", "9.25", "--width", "1600", "--height", "900", "--frames", "24"],
        ),
        (
            "preset2_first_street_carts",
            ["--headless", "--scene", "ivc_live", "--preset", "2", "--solar-hour", "9.50", "--width", "1600", "--height", "900", "--frames", "30"],
        ),
        (
            "preset3_great_bath_pathtraced",
            ["--headless", "--scene", "ivc_live", "--preset", "3", "--solar-hour", "10.25", "--samples", "8", "--width", "1600", "--height", "900", "--frames", "64"],
        ),
        (
            "preset4_pashupati_seal_pathtraced",
            ["--headless", "--scene", "ivc_live", "--preset", "4", "--solar-hour", "14.35", "--samples", "8", "--width", "1600", "--height", "900", "--frames", "64"],
        ),
    ]
    rendered_pngs: list[str] = []
    for stem, p_args in presets:
        ppm_p = OUT_DIR / f"{stem}.ppm"
        png_p = OUT_DIR / f"{stem}.png"
        run_studio_cmd([*p_args, "--screenshot", str(ppm_p)], env)
        ppm_to_png(ppm_p, png_p)
        rendered_pngs.append(str(png_p))

    # 3. Verify upstream /mnt/d/1-Projects/0-RealityTransformer has zero modifications
    upstream_status = subprocess.run(
        ["git", "-C", "/mnt/d/1-Projects/0-RealityTransformer", "status", "--porcelain"],
        capture_output=True,
        text=True,
        check=False,
    )
    upstream_clean = (upstream_status.returncode == 0) and (len(upstream_status.stdout.strip()) == 0)

    report = {
        "stage_metrics": parsed,
        "gate3_stage_load_under_3s": parsed.get("stage_load_ms", 9999.0) < 3000.0,
        "benchmark_frames": n_bench_frames,
        "steady_state_raster_pbr_fps": steady_fps,
        "gate3_gate4_fps_over_60": steady_fps > 60.0,
        "vram_before": vram_before,
        "vram_after": vram_after,
        "gate3_vram_under_4gb": 0.0 < vram_after.get("vram_used_mb", 9999.0) < 4096.0,
        "rendered_milestone_pngs": rendered_pngs,
        "upstream_reality_transformer_zero_modifications": upstream_clean,
    }
    REPORT_OUT.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
