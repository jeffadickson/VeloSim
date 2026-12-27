#!/bin/bash
# Runs the programs of this folder with a Verilator and prints those that it gets wrong: check.sh [VERILATOR] [WORK]
# The constraints of the rand_ programs need a solver, see VERILATOR_SOLVER in ../README.md.
export V=${1:-verilator}
W=${2:-$(mktemp -d)}; mkdir -p "$W"; export W
one() {
    n=$(basename "$1" .sv)
    for o in -O3 -O0; do
        d=$W/$n$o
        if ! timeout 300 "$V" --binary --assert --timing -Wno-fatal -Wno-lint -Wno-style $o --top-module t --x-assign 0 --x-initial 0 --Mdir "$d" "$1" > "$d.log" 2>&1; then
            echo "$n $o: can't be built: $(grep -m1 -E '%Error|error:' "$d.log" | cut -c1-120)"; continue
        fi
        timeout 60 "$d/Vt" > "$d.out" 2>&1; code=$?
        if [ $code = 124 ]; then echo "$n $o: never ends"
        elif grep -v '^- ' "$d.out" | awk '$1 != $2 {bad = 1} END {exit !(bad || !NR)}'; then echo "$n $o: wrong"
        elif [ $code != 0 ]; then echo "$n $o: ends with $code"; fi
    done
}
export -f one
printf '%s\n' "$(cd "$(dirname "$0")" && pwd)"/*.sv | xargs -P 4 -I{} bash -c 'one {}' | sort
