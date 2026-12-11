#!/usr/bin/env bash
# Independent one-worker build; output root must be new and on a Linux filesystem.
set -euo pipefail
src=$(cd "$(dirname "$0")/../.." && pwd)
fe=${1:?frontend checkout required}
out=${2:?new private output root required}
test -d "$src" && test -d "$fe/cpp" && test -d "$(dirname "$out")"
test ! -e "$out"
mkdir "$out"
git -C "$src" archive e4122df8c6a50d3fe879f9030597b2e0cbb19f37 | tar -x -C "$out"
mkdir "$out/frontend"
git -C "$fe" archive 759c1e279951d9c545538b4042e810a1f6cb0c47 | tar -x -C "$out/frontend"
{
  uname -a
  cmake --version
  clang++-19 --version
  g++-14 --version
  iverilog -V
} > "$out/versions.txt" 2>&1
cmake -S "$out" -B "$out/build" -G Ninja -DCMAKE_CXX_COMPILER=clang++-19 -DCMAKE_C_COMPILER=clang-19 -DVELOSIM_BUILD_COMPILER=ON -DVELOSIM_VFE_CPP_DIR="$out/frontend/cpp" -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release > "$out/configure.log" 2>&1
cmake --build "$out/build" --parallel 1 > "$out/build.log" 2>&1
ctest --test-dir "$out/build" -N > "$out/ctest-list.txt" 2>&1
ctest --test-dir "$out/build" --output-on-failure --no-tests=error > "$out/ctest.txt" 2>&1
"$out/build/bin/velosim_cc" --help > "$out/cli-help.txt" 2>&1
