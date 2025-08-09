#!/usr/bin/env bash
set -euo pipefail

: "${BUILD_DIR:?need BUILD_DIR}"
: "${BIN_DIR:?need BIN_DIR}"
: "${LIB_DIR:?need LIB_DIR}"

APP="${BIN_DIR}/mem_leak_app"
OUT_DIR="${BUILD_DIR}/profile"
mkdir -p "${OUT_DIR}"

# Run app to produce gmon.out (requires build with -pg)
export LD_LIBRARY_PATH="${LIB_DIR}:${LD_LIBRARY_PATH:-}"
(
  cd "${BIN_DIR}"
  echo "[gprof] Running ${APP} to generate gmon.out..."
  "${APP}" >/dev/null 2>&1 || true
)

GMON_PATH="${BIN_DIR}/gmon.out"
if [[ ! -f "${GMON_PATH}" ]]; then
  echo "[gprof] ERROR: gmon.out not found. Rebuild with -DENABLE_GPROF=ON or per-target flag." >&2
  exit 1
fi

# Save raw gprof text
GPROF_TXT="${OUT_DIR}/gprof.txt"
(echo "[gprof] Saving gprof report to ${GPROF_TXT}" && gprof "${APP}" "${GMON_PATH}" >"${GPROF_TXT}") || true

# Try to use gprof2dot + dot if available (prefer local venv)
SVG="${OUT_DIR}/call_graph.svg"
# Determine project root (repo root is parent of tools/)
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
VENV_GPROF2DOT="${PROJECT_ROOT}/.venv/bin/gprof2dot"

GPROF2DOT_BIN=""
if [[ -x "${VENV_GPROF2DOT}" ]]; then
  GPROF2DOT_BIN="${VENV_GPROF2DOT}"
elif command -v gprof2dot >/dev/null 2>&1; then
  GPROF2DOT_BIN="$(command -v gprof2dot)"
fi

if [[ -n "${GPROF2DOT_BIN}" ]] && command -v dot >/dev/null 2>&1; then
  echo "[gprof] Generating call graph SVG at ${SVG}"
  # Generate left-to-right graph and prune very small edges to reduce noise
  "${GPROF2DOT_BIN}" -f prof "${GPROF_TXT}" | dot -Grankdir=LR -Tsvg -o "${SVG}"
else
  echo "[gprof] Skipping SVG generation (gprof2dot and/or dot not found)." >&2
  echo "[gprof] You can use a local venv without root:" >&2
  echo "[gprof]   python3 -m venv .venv && . .venv/bin/activate && pip install gprof2dot" >&2
  echo "[gprof]   sudo apt-get install graphviz" >&2
fi

echo "[gprof] Done. Artifacts in ${OUT_DIR}"
