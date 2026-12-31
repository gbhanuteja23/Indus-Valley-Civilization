#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

# Prefer discrete NVIDIA dGPU on dual-GPU WSL2 Mesa D3D12 systems
export MESA_D3D12_DEFAULT_ADAPTER_NAME="${MESA_D3D12_DEFAULT_ADAPTER_NAME:-NVIDIA}"

BIN="${ROOT_DIR}/build/bin/RealityTransformer"
PY_BIN="${ROOT_DIR}/.venv/bin/python"
if [[ ! -x "${PY_BIN}" ]]; then
    PY_BIN="python3"
fi

MODE="${1:-studio}"
shift || true

case "${MODE}" in
    studio)
        exec "${BIN}" --scene ivc_live "$@"
        ;;
    train-policy)
        exec "${PY_BIN}" "${ROOT_DIR}/scripts/ivc_sim/ivc_world_model.py" "$@"
        ;;
    stream-bridge)
        exec "${PY_BIN}" "${ROOT_DIR}/scripts/ivc_sim/ivc_world_model.py" --stream-udp "$@"
        ;;
    rebuild-city)
        exec "${PY_BIN}" "${ROOT_DIR}/scripts/ivc_sim/build_city_usda.py" "$@"
        ;;
    render-presets)
        OUT_DIR="${ROOT_DIR}/build/v1_renders"
        mkdir -p "${OUT_DIR}"
        "${BIN}" --headless --scene ivc_live --preset 1 --solar-hour 9.25 --width 1600 --height 900 --frames 24 --screenshot "${OUT_DIR}/preset1_citadel_lowertown.ppm"
        "${BIN}" --headless --scene ivc_live --preset 2 --solar-hour 9.50 --width 1600 --height 900 --frames 30 --screenshot "${OUT_DIR}/preset2_first_street_carts.ppm"
        "${BIN}" --headless --scene ivc_live --preset 3 --solar-hour 10.25 --samples 8 --width 1600 --height 900 --frames 48 --screenshot "${OUT_DIR}/preset3_great_bath_pathtraced.ppm"
        "${BIN}" --headless --scene ivc_live --preset 4 --solar-hour 14.35 --samples 8 --width 1600 --height 900 --frames 64 --screenshot "${OUT_DIR}/preset4_pashupati_seal_pathtraced.ppm"
        echo "Rendered all 4 presets into ${OUT_DIR}"
        ;;
    *)
        echo "Usage: $0 {studio|train-policy|stream-bridge|rebuild-city|render-presets} [extra args...]"
        exit 1
        ;;
esac
