#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
DISK_CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"

echo "[1/5] Verifying GF(2) jump polynomials against basis vectors..."
python3 "$ROOT/scripts/gen_jump_polys.py" --verify-basis

echo "[2/5] Running Rattle proofs (dsp_core, base, opt)..."
cd "$ROOT"
bazel test --nocache_test_results --override_module=rattle="$RATTLE_DSP/rattle" --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" --disk_cache="$DISK_CACHE" \
  @rattle_dsp_proofs//dsp_core:dsp_core_test \
  //base:rand_xoshiro_base_test \
  //opt:rand_xoshiro_opt_test

echo "[3/5] Building FFI bridge shared library..."
bazel build --override_module=rattle="$RATTLE_DSP/rattle" --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" --disk_cache="$DISK_CACHE" \
  //:rand_xoshiro_bridge \
  //:librand_xoshiro_rattle.so

mkdir -p "$ROOT/build"
cp -f "$ROOT/bazel-bin/librand_xoshiro_rattle.so" "$ROOT/build/librand_xoshiro_rattle.so"
chmod 755 "$ROOT/build/librand_xoshiro_rattle.so"

echo "[4/5] Building & running FFI parity + benchmark harness (pinned CPU 0)..."
cc -O2 -Wall -Wextra -Werror \
  "$ROOT/harness/test_and_bench_ffi.c" \
  -L"$ROOT/build" -lrand_xoshiro_rattle \
  -Wl,-rpath,"$ROOT/build" \
  -o "$ROOT/build/test_and_bench_ffi"

if command -v taskset >/dev/null 2>&1; then
  taskset -c 0 "$ROOT/build/test_and_bench_ffi"
else
  "$ROOT/build/test_and_bench_ffi"
fi

echo "[5/5] Checking duplicate proofs against dsp_core..."
if [[ -f "$RATTLE_DSP/docs/dsp/tools/dup_scan.py" ]]; then
  python3 "$RATTLE_DSP/docs/dsp/tools/dup_scan.py" --min 2 --extra "$ROOT"
fi

echo "ALL CHECKS PASSED."
