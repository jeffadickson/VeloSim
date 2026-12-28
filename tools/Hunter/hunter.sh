#!/bin/bash
# Keeps Hunter (hunter.cpp) going: fetches and builds the newest main of VeloSim and its front end, runs random designs until
# the timed runs of the night begin, and starts again at 7:00 AM with what was merged since. After three hours (RENEW, in seconds) it also takes
# what was merged during the day.
#
#     hunter.sh [options for Hunter, such as --jobs 4]
#
# ROOT (~/velosim-random) gets its own clones, builds and scratch files, and OUT (/mnt/j/dev/hunter) the results:
# status.txt with the counts and findings.md with new failures. hunter.ps1 starts it with Windows and shows its status.
# Another machine has its own values in ROOT/settings, which setup.sh writes, and its finds come here with sync.sh.
# Stop it with: touch $OUT/stop. It starts nothing new while $OUT/pause exists.
set -u
export DOTNET_ROOT=$HOME/.dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH=$HOME/.dotnet:/usr/local/bin:/usr/bin:/bin CXX=clang++-19 DOTNET=$HOME/.dotnet/dotnet
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=${ROOT:-$HOME/velosim-random}; [ -f "$ROOT/settings" ] && . "$ROOT/settings"
OUT=${OUT:-/mnt/j/dev/hunter}
export VERILATOR=${VERILATOR:-$HOME/velosim-speed/verilator-5.050/bin/verilator} HUNTER_MACHINE=${MACHINE:-} HUNTER_PAUSE=${HUNTER_PAUSE:-/mnt/j/dev/hunter/pause}
[ -n "${SLANG:-}" ] && export SLANG
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never WSLENV=${WSLENV:+$WSLENV:}GCM_INTERACTIVE   # no sign-in window in the background
OPTIONS=(${FIRST:+--begin "$FIRST"} ${JOBS:+--jobs "$JOBS"}); [ "${NIGHT:-yes}" = yes ] || OPTIONS+=(--nights)
THIS=$(cksum < "$0")
SLANG_HOME=${SLANG_HOME:-/mnt/j/dev/veloformal/.tools/oss-cad-suite}
SRC=$ROOT/src; RAILWAY=13cd00e3342683d21f19229c272b2dfc9bebfd7d   # as in the nightly
LOGFORGE=2fc016cfefff9ecd18ca97f0fa24ecbd75aabfa9
RENEW=${RENEW:-10800}
mkdir -p "$SRC" "$ROOT/work" "$OUT"
exec 9> "$ROOT/lock"; flock -n 9 || { echo "it runs already"; exit 1; }
renice -n 19 $$ > /dev/null
[ -n "${HUNTER_AGAIN:-}" ] || rm -f "$ROOT/stop" "$OUT/stop" "$OUT/pause" "$OUT/gpu"; unset HUNTER_AGAIN
cp "$HERE/hunter.ps1" "$OUT/"   # Windows starts it from there
[ -n "${WSL_DISTRO_NAME:-}" ] && echo "$WSL_DISTRO_NAME" > "$OUT/distro.txt"
stopped() { [ -e "$ROOT/stop" ] || [ -e "$OUT/stop" ]; }
# Whether Hunter has to stand still: somebody paused it, or a timed run or the test of a pull request holds its lock. The list of locks is read,
# because trying a lock could make its owner fail.
busy() { local f; [ -e "$OUT/pause" ] && return 0; for f in speed nightly pr; do [ -e "$HOME/velosim-$f/lock" ] && grep -q ":$(stat -c %i "$HOME/velosim-$f/lock") " /proc/locks && return 0; done; return 1; }
night() { [ "${NIGHT:-yes}" = yes ] || return 1; local t; t=$((10#$(date +%H%M))); [ $t -lt 700 ] || [ $t -ge 2340 ]; }
tree() { local c; for c in $(pgrep -P "$1"); do echo "$c"; tree "$c"; done; }   # all that a program started. ninja gives each compiler a group of its own
leftovers() {   # ends what a Hunter that crashed or was killed left running. All that it started carries the name of its folder
    local p own=" $$ $(tree $$ | tr '\n' ' ')"
    for p in $(grep -lzxF "HUNTER_ROOT=$ROOT" /proc/[0-9]*/environ 2> /dev/null | cut -d/ -f3); do
        [[ "$own" == *" $p "* ]] || { say "ending $p, which was left behind"; kill -KILL "$p" 2> /dev/null; }
    done
}
phase() { echo "$*" > "$OUT/phase.txt"; }   # for the status window: a word, then what it means
phase starting
(while kill -0 $$ 2> /dev/null; do touch "$OUT/alive"; sleep 5; done) 9>&- &   # tells the window that this script runs
helpers=$!
# Whether somebody uses the PC. Windows knows, and without an answer Hunter behaves as if somebody did.
P=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
[ -x $P ] && { (cd "$OUT" && exec $P -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w "$OUT/hunter.ps1")" -Watch) > /dev/null 2>&1 < /dev/null 9>&- & helpers+=" $!"; }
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

newer() {   # whether main has something that wasn't built or tried yet, and is the same as ten minutes ago, because changes often come in pairs
    local r now=""
    for r in VeloSim velosim-frontend; do now+=$(timeout 60 git -C "$SRC/$r" ls-remote origin refs/heads/main 2> /dev/null | cut -f1)" "; done
    local same=0; [ "$now" = "$seen" ] && same=1; seen=$now
    [ ${#now} = 82 ] && [ $same = 1 ] && [ "$now" != "$(heads | tr '\n' ' ')" ] && [ "$now" != "$(cat "$ROOT/tried" 2> /dev/null)" ]
}

projects() {   # the testbenches of Jeff's other repositories, one file each. Those left out need files or arguments that their own scripts make
    local r skip='(^|/)(evidence|build|\.tools)/|mt2/tests|tb_(axi_ecc_system|bitmanip|exec|multiplier_exhaustive|packet|packet_demo|trace|formal_model_context|mister_cdc)\.|bch_trial|fractions\.|thermal_tb|ecc_sweep|hash_tb|nor_tb|secure_tb|library_replay'
    mkdir -p "$ROOT/projects"
    for r in CDCForge RISCue Verilog-IP fpga-starwars-kv260; do
        if [ -d "$ROOT/projects/$r/.git" ]; then timeout 120 git -C "$ROOT/projects/$r" fetch -q --depth 1 origin HEAD && git -C "$ROOT/projects/$r" checkout -q --detach FETCH_HEAD
        else timeout 600 git clone -q --depth 1 "https://github.com/jeffadickson/$r.git" "$ROOT/projects/$r"; fi || say "could not fetch $r"
    done
    rm -rf "$ROOT/work/projects"; mkdir -p "$ROOT/work/projects"
    for r in "$ROOT"/projects/*/; do dotnet "$TOOLS/generator/bin/Release/net11.0/generator.dll" own "${r%/}" "$ROOT/work/projects" --skip "$skip"; done > "$ROOT/projects.log" 2>&1
}

build() {
    bash "$BUILD" native "$SRC" "$ROOT/build" > "$ROOT/build-native-front.log" 2>&1 || { rm -rf "$ROOT/build/front"; say "no native front end, see $ROOT/build-native-front.log; using the usual one"; }
    bash "$BUILD" front "$SRC" "$ROOT/build" > "$ROOT/build-front.log" 2>&1 && bash "$BUILD" generator "$SRC" "$ROOT/build" > "$ROOT/build-generator.log" 2>&1 && bash "$BUILD" reader "$SRC" "$ROOT/build" "$(nproc --ignore=6)" > "$ROOT/build-native.log" 2>&1
}

build_unless_stopped() {   # build, or 1 if it fails or is stopped. It stands still while Hunter has to, and ends when the night begins
    local b was; was=$(cat "$OUT/phase.txt")
    build 9>&- & b=$!
    while kill -0 $b 2> /dev/null; do
        if stopped || night; then kill -KILL $b $(tree $b) 2> /dev/null
        elif busy; then kill -STOP $b $(tree $b) 2> /dev/null; phase paused
        elif [ "$(cat "$OUT/phase.txt")" = paused ]; then phase "$was"; kill -CONT $b $(tree $b) 2> /dev/null; fi
        sleep 2
    done
    wait $b
}

BUILD=$HERE/build.sh

# velosim-gpu-model for the GPU switch, built by Windows' clang, because WSL has no Vulkan driver for the GPU. GPU_HOME holds wgpu-native: include/webgpu,
# lib/wgpu_native.lib and bin/wgpu_native.dll. Without it or without clang there is no GPU, and all else works.
gpu_program() {
    local clang=${GPU_CLANG:-/mnt/c/Program Files/LLVM/bin/clang++.exe} at=${GPU_HOME:-$OUT/gpu-program} sum f
    [ -d "$at/include" ] && [ -x "$clang" ] || return
    sum=$(cd "$SRC/VeloSim/native" && find gpu -type f | sort | xargs cksum | cksum)
    if [ "$sum" != "$(cat "$at/built" 2> /dev/null)" ] || [ ! -e "$at/bin/velosim-gpu-model.exe" ]; then
        rm -rf "$at/src" "$at/obj"; mkdir -p "$at/src" "$at/obj" "$at/bin"; cp -r "$SRC/VeloSim/native/gpu" "$at/src/"
        for f in "$at"/src/gpu/model/*.cpp; do f=${f##*/}; echo "$f"; done | (cd "$at" && xargs -P 4 -I{} timeout 600 "$clang" -std=c++20 -O2 -DVELOSIM_GPU_HAS_WGPU=1 -I include -c src/gpu/model/{} -o obj/{}.o) > "$ROOT/build-gpu.log" 2>&1 < /dev/stdin \
            && (cd "$at" && timeout 600 "$clang" obj/*.o lib/wgpu_native.lib -o bin/velosim-gpu-model.exe) >> "$ROOT/build-gpu.log" 2>&1 < /dev/null && echo "$sum" > "$at/built" \
            || { say "no program for the GPU, see $ROOT/build-gpu.log"; return; }
    fi
    export GPU=$at/bin/velosim-gpu-model.exe
}

exchange() {   # finds and counts to and from other machines, every half hour
    [ "${SYNC:-no}" != no ] && [ $((SECONDS - exchanged)) -ge 1800 ] || return
    exchanged=$SECONDS
    (bash "$SRC/VeloSim/tools/Hunter/sync.sh" 2>&1 | tail -5 | while read -r l; do say "results: $l"; done) 9>&- &
}
exchanged=-1800

main() {   # a function, so that bash has read all of it if this file changes during a run
failures=0
while ! stopped; do
    if night; then phase night; sleep 5; continue; fi
    if busy; then phase paused; sleep 2; continue; fi
    phase fetching
    fetch || say "could not fetch the newest sources; going on with the ones here"
    # A newer hunter.sh takes over by itself. The process stays the same.
    [ "$HERE" = "$SRC/VeloSim/tools/Hunter" ] && [ "$(cksum < "$HERE/hunter.sh")" != "$THIS" ] && { say "going on with the newer hunter.sh"; kill $helpers 2> /dev/null; HUNTER_AGAIN=1 exec bash "$HERE/hunter.sh" "$@"; }
    heads | tr '\n' ' ' > "$ROOT/tried"   # if they don't build, newer() waits for others
    if [ "$(heads)" != "$(cat "$ROOT/built" 2> /dev/null)" ]; then
        say "building $(heads | cut -c1-8 | xargs)"
        phase "building $(heads | cut -c1-8 | head -1)"
        [ -e "$OUT/status.txt" ] && sed -i "2s/.*/Building the newest VeloSim. The counts are from before./" "$OUT/status.txt"
        if build_unless_stopped; then heads > "$ROOT/built"
        elif stopped; then break
        elif night; then continue
        elif [ -s "$ROOT/built" ]; then   # back to the last pair that built: sources and programs must match
            say "the newest sources do not build, see $ROOT/build-*.log; going back"
            { read -r v; read -r f; } < "$ROOT/built"
            git -C "$SRC/VeloSim" checkout -q --detach "$v"; git -C "$SRC/velosim-frontend" checkout -q --detach "$f"
            build_unless_stopped || { stopped && break; night && continue; say "the earlier sources do not build either"; phase failed; exit 1; }
        else say "the build failed, see $ROOT/build-*.log"; phase failed; exit 1; fi
    fi
    TOOLS=$SRC/VeloSim/tools/RandomDesigns; [ -e "$SRC/VeloSim/tools/Hunter/hunter.cpp" ] || TOOLS=$HERE/../RandomDesigns
    rm -rf "$ROOT/tools"; mkdir "$ROOT/tools"; cp -r "$TOOLS" "$TOOLS/../Hunter" "$ROOT/tools/"   # so that nobody changes them during a run
    TOOLS=$ROOT/tools/RandomDesigns
    clang++-19 -std=c++2c -O3 -march=native -Wall -Wextra -pthread -isystem "$SRC/RailwayForge/ports/cpp26/include" \
        -isystem "$SRC/LogForge/sdks/cpp/include" "$TOOLS/../Hunter/hunter.cpp" -o "$ROOT/hunter" || { phase failed; exit 1; }
    projects
    export VFE=$SRC/velosim-frontend/csharp/src/Vfe.Cli/bin/Release/net11.0/vfe-cs.dll READER VELOSIM_SOURCE=$SRC/VeloSim BLAME_ROOT=$ROOT
    [ -x "$ROOT/build/front/vfe-cs" ] && VFE=$ROOT/build/front/vfe-cs   # the same program, but it starts at once
    READER=$(find "$ROOT/build" -name velosim_csharp_uhdm -type f | head -1)
    [ -x "$ROOT/wavediff/wavediff" ] && export WAVEDIFF=$ROOT/wavediff/wavediff   # names the first wrong signals. It needs GCC 16, so it is not built here
    # Verilator's models ask a solver for random values with constraints. A Windows program ends its lines in a way they can't read.
    if [ -z "${VERILATOR_SOLVER:-}" ] && ! command -v z3 > /dev/null; then
        Z3=/mnt/j/dev/veloformal/.tools/oss-cad-suite
        printf '#!/bin/sh\nPATH=%s/lib:$PATH WSLENV=PATH/l %s/bin/z3.exe "$@" | sed -u "s/\\r$//"\n' "$Z3" "$Z3" > "$ROOT/z3"
        chmod +x "$ROOT/z3"; "$ROOT/z3" --version > /dev/null 2>&1 && [ -x "$Z3/bin/z3.exe" ] && export VERILATOR_SOLVER="$ROOT/z3 --in"
    fi
    # slang sorts refused designs into legal and illegal ones. A Windows program will do, and none too.
    if [ -z "${SLANG:-}" ] && [ -x "$SLANG_HOME/bin/slang.exe" ]; then
        printf '#!/bin/sh\nPATH=%s/bin:%s/lib:$PATH WSLENV=PATH/l exec %s/bin/slang.exe "$@"\n' "$SLANG_HOME" "$SLANG_HOME" "$SLANG_HOME" > "$ROOT/slang"
        chmod +x "$ROOT/slang"; "$ROOT/slang" --version > /dev/null 2>&1 && export SLANG=$ROOT/slang
    fi
    # Arcilator gives one more opinion on hardware. Without it all else works. ARCILATOR=no leaves it out.
    unset CIRCT
    if [ "${ARCILATOR:-yes}" = yes ]; then
        ROOT=$ROOT bash "$SRC/VeloSim/tools/Hunter/setup.sh" arcilator > "$ROOT/arcilator.log" 2>&1 9>&- || say "no Arcilator, see $ROOT/arcilator.log"
        CIRCT=$(ls -d "$ROOT"/programs/circt-*/bin 2> /dev/null | grep -v '[.]new/' | tail -1); [ -n "$CIRCT" ] && export CIRCT || unset CIRCT
    fi
    unset GPU; gpu_program
    say "running"
    phase running
    HUNTER_ROOT=$ROOT "$ROOT/hunter" --source "$SRC/VeloSim" --tools "$TOOLS" --out "$OUT" --work "$ROOT/work" "${OPTIONS[@]}" "$@" 9>&- 2> "$ROOT/hunter-errors.log" &
    runner=$!; seen=""; asked=$SECONDS; since=$SECONDS; renew=""
    while kill -0 $runner 2> /dev/null; do
        stopped && kill -TERM $runner
        busy || exchange
        if [ -z "$renew" ] && [ $((SECONDS - since)) -ge $((RENEW - 600)) ] && [ $((SECONDS - asked)) -ge $((RENEW < 600 ? RENEW : 600)) ] && ! busy; then
            asked=$SECONDS
            newer && [ $((SECONDS - since)) -ge $RENEW ] && { renew=1; say "main has something newer"; kill -TERM $runner; }
        fi
        sleep 2
    done
    wait $runner; code=$?
    say "Hunter ended with $code $(tail -c 300 "$ROOT/hunter-errors.log" | tr '\n' ' ')"
    leftovers
    [ -n "$renew" ] && ! stopped && { failures=0; continue; }
    [ $code = 75 ] && { failures=0; continue; }
    [ $code = 0 ] && break
    failures=$((failures + 1)); [ $failures -ge 3 ] && { say "it failed three times"; phase failed; exit 1; }
    sleep 60
done
phase stopped
}
main "$@"; exit
