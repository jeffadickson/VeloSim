#!/usr/bin/env bash
# Header injection is an explicit build-only portability adaptation, not a source fix.
set -euo pipefail
out=${1:?existing private source/build root required}
test -d "$out/build"
cmake -S "$out" -B "$out/build" '-DCMAKE_CXX_FLAGS=-include cstring' > "$out/configure-adapted.log" 2>&1
cmake --build "$out/build" --parallel 1 > "$out/build-adapted.log" 2>&1
ctest --test-dir "$out/build" -N > "$out/ctest-list.txt" 2>&1
ctest --test-dir "$out/build" --output-on-failure --no-tests=error > "$out/ctest.txt" 2>&1
"$out/build/bin/velosim_cc" --help > "$out/cli-help.txt" 2>&1
