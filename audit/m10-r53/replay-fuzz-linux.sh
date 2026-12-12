#!/usr/bin/env bash
# Recheck AFL timeout candidates independently. Each compiler child is owned by
# GNU timeout; only that child tree is signaled. Nonzero diagnostics are retained.
set -euo pipefail
cc=${1:?private compiler executable required}
findings=${2:?AFL hangs directory required}
out=${3:?new private replay root required}
test -f "$cc" && test -d "$findings" && test -d "$(dirname "$out")" && test ! -e "$out"
mkdir "$out"
export LLVM_PROFILE_FILE=/dev/null
export ASAN_OPTIONS=abort_on_error=1:detect_leaks=0:symbolize=0
printf 'candidate,input_sha256,exit_code\n' > "$out/results.csv"
index=0
for input in "$findings"/id:*; do
  test -f "$input" || continue
  name=$(printf 'candidate-%03d' "$index")
  mkdir "$out/$name"
  cp "$input" "$out/$name/input.sv"
  set +e
  timeout --signal=TERM --kill-after=1s 5s "$cc" --cc --top top --Mdir "$out/$name/gen" "$out/$name/input.sv" > "$out/$name/stdout" 2> "$out/$name/stderr"
  status=$?
  set -e
  printf '%s,%s,%s\n' "$name" "$(sha256sum "$out/$name/input.sv" | cut -d' ' -f1)" "$status" >> "$out/results.csv"
  index=$((index+1))
done
