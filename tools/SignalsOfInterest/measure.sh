#!/bin/bash
# Counts instructions per clock cycle of small designs in VeloSim and Verilator, and compares their results.
#   VFE="dotnet .../vfe-cs.dll" READER=.../velosim_csharp_uhdm VERILATOR=.../verilator measure.sh OUT [design...]
# EXTRA holds options for both generators, for example --coverage-line. Needs valgrind. See docs/signals-of-interest.md.
set -u
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../.." && pwd)
mkdir -p "$1"; out=$(cd "$1" && pwd); shift
[ $# = 0 ] && set -- $(cd "$here/designs" && ls *.sv | sed 's/\.sv$//')
cxx=${CXX:-clang++-19}

per_cycle() { # model name
  local n counts=()
  for n in 1000 2000; do
    valgrind --tool=callgrind --callgrind-out-file="callgrind.$2.$n" "$1" "+n=$n" > "result.$2" 2> "log.$2"
    counts+=("$(awk '/Collected/ {print $4}' "log.$2")")
  done
  [ -n "${counts[1]}" ] && echo $(((counts[1] - counts[0]) / 1000)) || echo failed
}

printf '%-14s %10s %10s\n' design VeloSim Verilator
for design; do
  source=$here/designs/$design.sv; mkdir -p "$out/$design"; cd "$out/$design" || exit 1
  rm -rf Vt.h model verilated result.*
  $VFE --no-skip-identical --uhdm graph.uhdm "$source" > front.log 2>&1
  "$READER" graph.uhdm Vt.h --settle-reads --self-driven ${EXTRA:-} > generate.log 2>&1 &&
    "$cxx" -std=c++20 -O3 -gline-tables-only -pthread -I. "-I$root/native/compiler" -DVS_TIMING_LOOP=1 -DVS_SELF_DRIVEN=1 \
      -DVS_SIM_TIME=100000000ULL -DVS_MULT=1ULL "$root/tools/M10Qualification/upstream_host.cpp" -o model > compile.log 2>&1
  "$VERILATOR" --binary --timing --assert -Wno-fatal ${EXTRA:-} --prefix Vt --top-module t "$source" -Mdir verilated \
    -MAKEFLAGS "CXX=$cxx LINK=$cxx" -CFLAGS -O3 > verilate.log 2>&1
  ours=$([ -x model ] && per_cycle ./model velosim || echo failed); theirs=$(per_cycle verilated/Vt verilator)
  same=$(cmp -s <(grep -E '^[0-9a-f]{8}$' result.velosim) <(grep -E '^[0-9a-f]{8}$' result.verilator) || echo '  results differ')
  printf '%-14s %10s %10s%s\n' "$design" "$ours" "$theirs" "$same"
done
