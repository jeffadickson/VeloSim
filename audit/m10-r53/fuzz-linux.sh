#!/usr/bin/env bash
# Bounded AFL++ blind-input smoke test of parser/elaborator/codegen, not a
# simulation oracle or coverage-guided campaign. Never touches original tests.
set -euo pipefail
cc=${1:?private compiler executable required}
out=${2:?new Linux-native fuzz root required}
probes=$(cd "$(dirname "$0")/probes" && pwd)
test -f "$cc" && test -d "$(dirname "$out")" && test ! -e "$out"
mkdir "$out" "$out/corpus"
cp "$probes/control.sv" "$out/corpus/control.sv"
cp "$probes/rand_one.sv" "$out/corpus/rand_one.sv"
cp "$probes/signed_wide.sv" "$out/corpus/signed_wide.sv"
export AFL_SKIP_CPUFREQ=1 AFL_NO_AFFINITY=1 AFL_NO_UI=1
export AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1
export ASAN_OPTIONS=abort_on_error=1:detect_leaks=0:symbolize=0
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
# The preceding compiler coverage run owns its profile. Fuzzing here is blind;
# prevent per-input profile output or an accidental default.profraw in the caller.
export LLVM_PROFILE_FILE=/dev/null
# An outer process-group deadline covers AFL's observed delayed shutdown.
timeout --kill-after=10s 75s afl-fuzz -n -m none -t 2000 -V 60 -s 530053 -i "$out/corpus" -o "$out/results" -- \
  "$cc" --cc --top top --Mdir "$out/generated" @@ > "$out/afl.log" 2>&1
