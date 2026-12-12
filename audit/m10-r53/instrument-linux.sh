#!/usr/bin/env bash
# Instrument the compiler/frontend explicitly: the repository option alone does
# not link velosim_options to those targets. Generated simulators are separate.
set -euo pipefail
src=${1:?private archived source root required}
raw=${2:?new raw output root required}
test -d "$src/frontend/cpp" && test -d "$(dirname "$raw")" && test ! -e "$raw"
mkdir "$raw"
cmake -S "$src" -B "$src/build-instrumented" -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++-19 -DCMAKE_C_COMPILER=clang-19 \
  -DVELOSIM_BUILD_COMPILER=ON -DVELOSIM_VFE_CPP_DIR="$src/frontend/cpp" \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_CXX_FLAGS=-include cstring -fsanitize=address,undefined -fno-omit-frame-pointer -fprofile-instr-generate -fcoverage-mapping' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined -fprofile-instr-generate' > "$raw/configure.log" 2>&1
cmake --build "$src/build-instrumented" --target velosim_cc velosim_compiler_tests --parallel 1 > "$raw/build.log" 2>&1
export LLVM_PROFILE_FILE="$raw/compiler-%p.profraw"
export ASAN_OPTIONS=detect_leaks=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
ctest --test-dir "$src/build-instrumented" -R '^compiler_codegen$' --output-on-failure --no-tests=error > "$raw/ctest.txt" 2>&1
llvm-profdata-19 merge -sparse "$raw"/*.profraw -o "$raw/compiler.profdata"
llvm-cov-19 report "$src/build-instrumented/bin/velosim_compiler_tests" -instr-profile="$raw/compiler.profdata" > "$raw/coverage.txt"
llvm-cov-19 export "$src/build-instrumented/bin/velosim_compiler_tests" -instr-profile="$raw/compiler.profdata" -summary-only > "$raw/coverage-summary.json"
