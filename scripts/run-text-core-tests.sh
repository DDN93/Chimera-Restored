#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
project_root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
test_root="$project_root/build/text-core-tests"
mkdir -p "$test_root"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I "$project_root/source/chimera/src/chimera/text_calibration" \
    "$project_root/source/chimera/src/chimera/text_calibration/core.cpp" \
    "$project_root/tests/text_calibration/core_tests.cpp" \
    -o "$test_root/core-tests"
# LeakSanitizer cannot run under the managed executor's ptrace environment.
# Address/undefined-behaviour instrumentation remains enabled.
ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}" "$test_root/core-tests" "$test_root/fixtures" "$project_root/config/text_calibration.ini"
