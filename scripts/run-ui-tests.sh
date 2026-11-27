#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p "$root/build/ui-tests"
"${CXX:-g++}" -std=c++17 -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
 -I "$root/source/chimera/src/chimera/text_calibration" \
 "$root/source/chimera/src/chimera/text_calibration/core.cpp" "$root/source/chimera/src/chimera/text_calibration/geometry.cpp" \
 "$root/tests/text_calibration/geometry_tests.cpp" -o "$root/build/ui-tests/geometry-tests"
ASAN_OPTIONS=detect_leaks=0 "$root/build/ui-tests/geometry-tests" "$root/build/ui-tests"
