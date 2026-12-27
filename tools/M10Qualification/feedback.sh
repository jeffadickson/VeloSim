#!/usr/bin/env bash
# Run in a fresh Linux directory. Use the packaged Verilator include path
# unless the caller supplies a different installation.
set -euo pipefail
cc=${1:?absolute velosim_cc path}
out=${2:?fresh absolute output directory}
case ${3:-feedback} in
    feedback|pipeline) design=${3:-feedback} ;;
    *) echo "expected feedback or pipeline" >&2; exit 2 ;;
esac
inc=${VERILATOR_ROOT:-/usr/share/verilator}/include
here=$(dirname "$(realpath "$0")")
test -x "$cc" && test -d "$inc" && test -d "$(dirname "$out")" || exit 2
mkdir "$out"
cd "$out"
cp "$here/$design.cpp" "$here/$design.sv" .
flags=(-O3 -fvectorize -fslp-vectorize -pthread)
measure() {
    local stage=$1
    shift
    /usr/bin/time -a -o costs.csv -f "$stage,%e,%M" timeout 120 "$@"
}
echo 'stage,seconds,max_rss_kib' > costs.csv
measure generate-vsim "$cc" --cc --threads 1 --top top --Mdir vsim --print-stats "$design.sv" 2>vsim.log
measure generate-reference verilator --cc --threads 1 --top-module top --Mdir ref "$design.sv"
measure build-vsim clang++-19 -std=c++26 "${flags[@]}" -Ivsim "$design.cpp" -o model
measure build-reference clang++-19 -std=c++20 "${flags[@]}" -Iref -I"$inc" -I"$inc/vltstd" "$design.cpp" ref/*.cpp "$inc"/verilated{,_threads}.cpp -o reference
echo 'model,cycles,checksum,seconds' > throughput.csv
for iteration in 1 2 3 4 5; do
    for model in model reference; do
        result=$(timeout 30 "./$model")
        echo "$model,$result" >> throughput.csv
    done
done
wc -c vsim/Vtop.h ref/*.cpp > sizes.txt
cat throughput.csv
