#!/usr/bin/env bash
# Build only. Does not install the DLL or update any source repository.
set -euo pipefail
CHIMERA_PACKAGE_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
CHIMERA_BUILD_DIR="${1:-$CHIMERA_PACKAGE_ROOT/build/x86}"
CHIMERA_DIAGNOSTICS="${CHIMERA_DIAGNOSTICS:-0}"
CHIMERA_BUILD_TARGETS=(monolith)
if [[ "$CHIMERA_DIAGNOSTICS" == 1 ]]; then
  CHIMERA_BUILD_TARGETS+=(cmf_payload_tests ctc_core_tests ctc_geometry_tests)
elif [[ "$CHIMERA_DIAGNOSTICS" != 0 ]]; then
  printf '%s\n' 'CHIMERA_DIAGNOSTICS must be 0 or 1' >&2
  exit 2
fi
python3 "$CHIMERA_PACKAGE_ROOT/scripts/verify-source.py"
cmake -S "$CHIMERA_PACKAGE_ROOT/source/chimera" -B "$CHIMERA_BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCHIMERA_BUILD_FALLBACK_TESTS="$CHIMERA_DIAGNOSTICS" \
  -DCHIMERA_BUILD_TEXT_TESTS="$CHIMERA_DIAGNOSTICS" \
  -DCMAKE_TOOLCHAIN_FILE="$CHIMERA_PACKAGE_ROOT/scripts/toolchain-mingw32.cmake"
cmake --build "$CHIMERA_BUILD_DIR" --target "${CHIMERA_BUILD_TARGETS[@]}" --parallel "${CHIMERA_JOBS:-4}"
file "$CHIMERA_BUILD_DIR/strings.dll"
sha256sum "$CHIMERA_BUILD_DIR/strings.dll"
printf '%s\n' 'Compiled candidate only. Perform the documented Windows/Halo tests before using it in your main installation.'
