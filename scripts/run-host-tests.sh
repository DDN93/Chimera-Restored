#!/usr/bin/env bash
# Development only. Halo never launches this script or the local HTTP fixture.
set -euo pipefail
CMF_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$CMF_ROOT"
CMF_BUILD="$CMF_ROOT/build/host-tests"
CMF_SOURCE="$CMF_ROOT/source/chimera/src/map_downloader"
mkdir -p "$CMF_BUILD" evidence/tests
CMF_CXX="${CXX:-g++}"
CMF_FLAGS=(-std=c++23 -O1 -g -Wall -Wextra -pthread -fno-omit-frame-pointer)
if [[ "${CMF_SANITIZERS:-1}" == 1 ]]; then
  CMF_FLAGS+=(-fsanitize=address,undefined)
fi
# LeakSanitizer was unavailable in the build host's tracing environment.
# Override ASAN_OPTIONS explicitly on an unrestricted development machine.
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
"$CMF_CXX" "${CMF_FLAGS[@]}" "$CMF_SOURCE/fallback/payload.cpp" \
  "$CMF_SOURCE/fallback/tests/payload_test.cpp" -lz -lzstd -o "$CMF_BUILD/payload-tests"
"$CMF_BUILD/payload-tests" | tee evidence/payload-tests.txt
"$CMF_CXX" "${CMF_FLAGS[@]}" -I"$CMF_SOURCE" tests/downloader_lifecycle_test.cpp \
  "$CMF_SOURCE/map_downloader.cpp" "$CMF_SOURCE/fallback/payload.cpp" \
  -lz -lzstd -o "$CMF_BUILD/lifecycle-tests"
"$CMF_BUILD/lifecycle-tests" | tee evidence/tests/lifecycle_test.txt
"$CMF_CXX" "${CMF_FLAGS[@]}" tests/html_tests.cpp "$CMF_SOURCE/fallback/html.cpp" \
  -o "$CMF_BUILD/html-tests"
"$CMF_BUILD/html-tests" | tee evidence/tests/html-tests.txt
"$CMF_CXX" "${CMF_FLAGS[@]}" tests/engine_runner.cpp "$CMF_SOURCE/fallback/engine.cpp" \
  "$CMF_SOURCE/fallback/html.cpp" "$CMF_SOURCE/fallback/payload.cpp" \
  -lcurl -lz -lzstd -o "$CMF_BUILD/engine-runner"
python3 tests/engine_integration.py "$CMF_BUILD/engine-runner"
if command -v pwsh >/dev/null 2>&1; then
  pwsh -NoProfile -File tests/maintenance-tests.ps1
fi
bash "$CMF_ROOT/scripts/run-text-core-tests.sh"
python3 "$CMF_ROOT/tests/check-fallback-preserved.py"
printf '%s\n' 'Host tests completed. Windows DLL loading and Halo tests remain separate.'
