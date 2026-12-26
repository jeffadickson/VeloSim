#!/bin/bash
# Keeps Hunter (hunter.cpp) going: fetches and builds the newest main of VeloSim and its front end, runs random designs until
# the timed runs of the night begin, and starts again at 7:00 AM with what was merged since.
#
#     hunter.sh [options for Hunter, such as --jobs 4]
#
# ROOT (~/velosim-random) gets its own clones, builds and scratch files, and OUT (/mnt/j/dev/hunter) the results:
# status.txt with the counts and findings.md with new failures. hunter.ps1 starts it with Windows and shows its status.
# Stop it with: touch $OUT/stop. It starts nothing new while $OUT/pause exists.
set -u
export PYTHONDONTWRITEBYTECODE=1 DOTNET_ROOT=$HOME/.dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH=$HOME/.dotnet:/usr/local/bin:/usr/bin:/bin CXX=clang++-19 DOTNET=$HOME/.dotnet/dotnet
export VERILATOR=${VERILATOR:-$HOME/velosim-speed/verilator-5.050/bin/verilator}
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=${ROOT:-$HOME/velosim-random}; OUT=${OUT:-/mnt/j/dev/hunter}
SLANG_HOME=${SLANG_HOME:-/mnt/j/dev/veloformal/.tools/oss-cad-suite}
SRC=$ROOT/src; RAILWAY=13cd00e3342683d21f19229c272b2dfc9bebfd7d   # as in the nightly
LOGFORGE=2fc016cfefff9ecd18ca97f0fa24ecbd75aabfa9
mkdir -p "$SRC" "$ROOT/work" "$OUT"
exec 9> "$ROOT/lock"; flock -n 9 || { echo "it runs already"; exit 1; }
renice -n 19 $$ > /dev/null
rm -f "$ROOT/stop" "$OUT/stop" "$OUT/pause"
cp "$HERE/hunter.ps1" "$OUT/"   # Windows starts it from there
stopped() { [ -e "$ROOT/stop" ] || [ -e "$OUT/stop" ]; }
phase() { echo "$*" > "$OUT/phase.txt"; }   # for the status window: a word, then what it means
phase starting
(while kill -0 $$ 2> /dev/null; do touch "$OUT/alive"; sleep 5; done) 9>&- &   # tells the window that this script runs
say() { echo "$(date '+%F %T') $*" | tee -a "$ROOT/hunter.log"; }
heads() { git -C "$SRC/VeloSim" rev-parse HEAD; git -C "$SRC/velosim-frontend" rev-parse HEAD; }

fetch() {   # the network has a time limit, because the router sometimes gives a wrong address
    local r
    for r in VeloSim velosim-frontend RailwayForge LogForge; do
        [ -d "$SRC/$r/.git" ] || timeout 900 git clone -q "https://github.com/jeffadickson/$r.git" "$SRC/$r" || return 1
    done
    git -C "$SRC/RailwayForge" checkout -q --detach $RAILWAY || return 1
    git -C "$SRC/LogForge" checkout -q --detach $LOGFORGE || return 1
    for r in VeloSim velosim-frontend; do
        timeout 120 git -C "$SRC/$r" fetch -q origin main || return 1
    done
    for r in VeloSim velosim-frontend; do git -C "$SRC/$r" checkout -q --detach FETCH_HEAD || return 1; done
}

projects() {   # the testbenches of Jeff's other repositories, one file each. Those left out need files or arguments that their own scripts make
    local r skip='(^|/)(evidence|build|\.tools)/|mt2/tests|tb_(axi_ecc_system|bitmanip|exec|multiplier_exhaustive|packet|packet_demo|trace|formal_model_context|mister_cdc)\.|bch_trial|fractions\.|thermal_tb|ecc_sweep|hash_tb|nor_tb|secure_tb|library_replay'
    mkdir -p "$ROOT/projects"
    for r in CDCForge RISCue Verilog-IP fpga-starwars-kv260; do
        if [ -d "$ROOT/projects/$r/.git" ]; then timeout 120 git -C "$ROOT/projects/$r" fetch -q --depth 1 origin HEAD && git -C "$ROOT/projects/$r" checkout -q --detach FETCH_HEAD
        else timeout 600 git clone -q --depth 1 "https://github.com/jeffadickson/$r.git" "$ROOT/projects/$r"; fi || say "could not fetch $r"
    done
    rm -rf "$ROOT/work/projects"; mkdir -p "$ROOT/work/projects"
    for r in "$ROOT"/projects/*/; do python3 "$TOOLS/../Hunter/own.py" "${r%/}" "$ROOT/work/projects" --skip "$skip"; done > "$ROOT/projects.log" 2>&1
}

build() {   # the reader at -O1, because one of its files takes a quarter of an hour at -O3
    (cd "$SRC/velosim-frontend/csharp" && dotnet build src/Vfe.Cli/Vfe.Cli.csproj -c Release --disable-build-servers) > "$ROOT/build-front.log" 2>&1 || return 1
    { cmake -S "$SRC/VeloSim" -B "$ROOT/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" -DCMAKE_C_COMPILER=clang-19 -DCMAKE_CXX_COMPILER=clang++-19 \
        -DCMAKE_CXX_FLAGS=-march=x86-64-v3 -DVFE_ENABLE_NATIVE_SIMD=OFF -DVELOSIM_BUILD_COMPILER=ON -DVELOSIM_BUILD_UHDM=OFF -DBUILD_TESTING=ON \
        -DVELOSIM_VFE_CPP_DIR="$SRC/velosim-frontend/cpp" && cmake --build "$ROOT/build" --target velosim_csharp_uhdm -j "$(nproc --ignore=6)"; } \
        > "$ROOT/build-native.log" 2>&1
}

build_unless_stopped() {   # build, or 1 if it fails or is stopped
    local b
    set -m; build 9>&- & b=$!; set +m   # its own process group, to stop all of it
    while kill -0 $b 2> /dev/null; do stopped && kill -TERM -- -$b 2> /dev/null; sleep 2; done
    wait $b
}

main() {   # a function, so that bash has read all of it if this file changes during a run
failures=0
while ! stopped; do
    hour=$(date +%H%M)
    if [ $((10#$hour)) -lt 700 ] || [ $((10#$hour)) -ge 2350 ]; then phase night; sleep 5; continue; fi
    if [ -e "$OUT/pause" ]; then phase paused; sleep 2; continue; fi
    phase fetching
    fetch || say "could not fetch the newest sources; going on with the ones here"
    if [ "$(heads)" != "$(cat "$ROOT/built" 2> /dev/null)" ]; then
        say "building $(heads | cut -c1-8 | xargs)"
        phase "building $(heads | cut -c1-8 | head -1)"
        [ -e "$OUT/status.txt" ] && sed -i "2s/.*/Building the newest VeloSim. The counts are from before./" "$OUT/status.txt"
        if build_unless_stopped; then heads > "$ROOT/built"
        elif stopped; then break
        elif [ -s "$ROOT/built" ]; then   # back to the last pair that built: sources and programs must match
            say "the newest sources do not build, see $ROOT/build-*.log; going back"
            { read -r v; read -r f; } < "$ROOT/built"
            git -C "$SRC/VeloSim" checkout -q --detach "$v"; git -C "$SRC/velosim-frontend" checkout -q --detach "$f"
            build_unless_stopped || { stopped && break; say "the earlier sources do not build either"; phase failed; exit 1; }
        else say "the build failed, see $ROOT/build-*.log"; phase failed; exit 1; fi
    fi
    TOOLS=$SRC/VeloSim/tools/RandomDesigns; [ -e "$SRC/VeloSim/tools/Hunter/hunter.cpp" ] || TOOLS=$HERE/../RandomDesigns
    rm -rf "$ROOT/tools"; mkdir "$ROOT/tools"; cp -r "$TOOLS" "$TOOLS/../Hunter" "$ROOT/tools/"   # so that nobody changes them during a run
    TOOLS=$ROOT/tools/RandomDesigns
    clang++-19 -std=c++2c -O3 -march=native -Wall -Wextra -pthread -isystem "$SRC/RailwayForge/ports/cpp26/include" \
        -isystem "$SRC/LogForge/sdks/cpp/include" "$TOOLS/../Hunter/hunter.cpp" -o "$ROOT/hunter" || { phase failed; exit 1; }
    projects
    export VFE=$SRC/velosim-frontend/csharp/src/Vfe.Cli/bin/Release/net11.0/vfe-cs.dll READER VELOSIM_SOURCE=$SRC/VeloSim
    READER=$(find "$ROOT/build" -name velosim_csharp_uhdm -type f | head -1)
    # slang sorts refused designs into legal and illegal ones. A Windows program will do, and none too.
    if [ -z "${SLANG:-}" ] && [ -x "$SLANG_HOME/bin/slang.exe" ]; then
        printf '#!/bin/sh\nPATH=%s/bin:%s/lib:$PATH WSLENV=PATH/l exec %s/bin/slang.exe "$@"\n' "$SLANG_HOME" "$SLANG_HOME" "$SLANG_HOME" > "$ROOT/slang"
        chmod +x "$ROOT/slang"; "$ROOT/slang" --version > /dev/null 2>&1 && export SLANG=$ROOT/slang
    fi
    say "running"
    phase running
    "$ROOT/hunter" --source "$SRC/VeloSim" --tools "$TOOLS" --out "$OUT" --work "$ROOT/work" "$@" 9>&- &
    runner=$!
    while kill -0 $runner 2> /dev/null; do stopped && kill -TERM $runner; sleep 2; done
    wait $runner; code=$?
    say "Hunter ended with $code"
    [ $code = 75 ] && { failures=0; continue; }
    [ $code = 0 ] && break
    failures=$((failures + 1)); [ $failures -ge 3 ] && { say "it failed three times"; phase failed; exit 1; }
    sleep 60
done
phase stopped
}
main "$@"; exit
