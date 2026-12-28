#!/bin/bash
# Checks what Hunter needs on Linux, and installs what is missing. On Windows, setup.ps1 (setup.cmd) runs it inside WSL.
#
#     setup.sh            Linux: shows what is missing, asks once, installs it and says how to start Hunter
#     setup.sh check      only shows it: "ok" or "MISSING", what, and what it is for. Ends with 1 if something is missing
#     setup.sh root       installs the packages of Ubuntu. As root
#     setup.sh arcilator  installs only Arcilator. hunter.sh does this by itself
#     setup.sh user       installs the rest in the home folder, writes ROOT/settings and fetches VeloSim. Not as root
#
# MACHINE is the name on every find (the host's name). OUT gets the results. SYNC is yes to send them to GitHub, or file.
set -u
ROOT=${ROOT:-$HOME/velosim-random}
DOTNET_VERSION=11.0.100
VERILATOR_COMMIT=848d926ebd4addacacd294dc84e35d9d4ae8078c   # v5.050, as on Jeff's PC. Another version has other faults
SLANG_VERSION=v12.1 SLANG_SUM=8a6930d28b12f40ec64e511186f4064ec52d518bd40ed520db8843ae57877d1f
CIRCT_VERSION=1.166.1 CIRCT_SUM=77f9c4e77a8d2b1d4b1437bece7960684272487ca23186660f5fbc313348a7d0
PACKAGES=(clang clang-19 g++ g++-14 cmake ninja-build make git curl ca-certificates iverilog z3 perl python3 autoconf flex bison help2man libfl-dev zlib1g-dev libicu74 util-linux procps)
export DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1 GIT_TERMINAL_PROMPT=${GIT_TERMINAL_PROMPT:-1}
VERILATOR_AT=$ROOT/programs/verilator-5.050 SLANG_AT=$ROOT/programs/slang-$SLANG_VERSION CIRCT_AT=$ROOT/programs/circt-$CIRCT_VERSION

installed() { dpkg-query -W -f '${Status}' "$1" 2> /dev/null | grep -q "ok installed"; }
missing_packages() { local p; for p in "${PACKAGES[@]}"; do installed "$p" || echo "$p"; done; }
bad=0
line() { if [ "$1" = 0 ]; then printf '  ok       %-18s %s\n' "$2" "$3"; else printf '  MISSING  %-18s %s\n' "$2" "$3"; bad=1; fi; }
check() {
    grep -q avx2 /proc/cpuinfo; line $? "AVX2" "the processor must have it. This can't be installed"
    [ "$(. /etc/os-release; echo "$ID $VERSION_ID")" = "ubuntu 24.04" ]; line $? "Ubuntu 24.04" "the packages are for this version"
    [ "$(df --output=avail -BG "$HOME" | tail -1 | tr -dc 0-9)" -ge 25 ]; line $? "25 GB of disk" "for builds. This can't be installed"
    local p; p=$(missing_packages | tr '\n' ' '); [ -z "$p" ]; line $? "Ubuntu packages" "${p:-compilers, CMake, Icarus and z3}"
    [ -d "$HOME/.dotnet/sdk/$DOTNET_VERSION" ]; line $? ".NET $DOTNET_VERSION" "for the front end and the generator"
    [ -x "$VERILATOR_AT/bin/verilator" ]; line $? "Verilator 5.050" "to compare with. Built from its source, about 10 minutes"
    "$SLANG_AT/slang" --version > /dev/null 2>&1; line $? "slang $SLANG_VERSION" "tells legal designs from illegal ones"
    "$CIRCT_AT/bin/arcilator" --version > /dev/null 2>&1; line $? "Arcilator $CIRCT_VERSION" "one more simulator to compare hardware with"
    [ -d "$ROOT/src/VeloSim/.git" ] && [ -s "$ROOT/settings" ]; line $? "VeloSim" "from GitHub, with your sign-in"
    return $bad
}

root() {
    export DEBIAN_FRONTEND=noninteractive
    local p; mapfile -t p < <(missing_packages); [ ${#p[@]} = 0 ] && return 0
    apt-get update -q && apt-get install -y -q --no-install-recommends "${p[@]}"
}

fetch() { curl -fsSL --retry 4 --connect-timeout 20 --max-time 1200 "$1" -o "$2"; }
dotnet() {
    [ -d "$HOME/.dotnet/sdk/$DOTNET_VERSION" ] && return 0
    echo "== .NET $DOTNET_VERSION"
    fetch https://dot.net/v1/dotnet-install.sh "$ROOT/programs/dotnet-install.sh" && bash "$ROOT/programs/dotnet-install.sh" --version $DOTNET_VERSION --install-dir "$HOME/.dotnet" --no-path
}
verilator() {
    [ -x "$VERILATOR_AT/bin/verilator" ] && return 0
    echo "== Verilator 5.050, which takes about 10 minutes"
    local s=$ROOT/programs/verilator-source; rm -rf "$s"
    timeout 900 git clone -q --depth 1 --branch v5.050 https://github.com/verilator/verilator.git "$s" || return 1
    [ "$(git -C "$s" rev-parse HEAD)" = $VERILATOR_COMMIT ] || { echo "This is not the Verilator that was expected."; return 1; }
    (cd "$s" && autoconf && ./configure --prefix="$VERILATOR_AT" CXX=g++ && make -j "$(nproc)" && make install) > "$ROOT/programs/verilator.log" 2>&1 || { rm -rf "$VERILATOR_AT"; tail -5 "$ROOT/programs/verilator.log"; return 1; }
    rm -rf "$s"
}
slang() {
    "$SLANG_AT/slang" --version > /dev/null 2>&1 && return 0
    echo "== slang $SLANG_VERSION"
    local f=$ROOT/programs/slang.tar.gz at
    fetch https://github.com/MikePopoloski/slang/releases/download/$SLANG_VERSION/slang-linux-x86_64.tar.gz "$f" && echo "$SLANG_SUM  $f" | sha256sum -c --quiet || return 1
    rm -rf "$SLANG_AT" "$SLANG_AT.new"; mkdir -p "$SLANG_AT.new" && tar -xzf "$f" -C "$SLANG_AT.new" || return 1
    at=$(find "$SLANG_AT.new" -type f -name slang | head -1); [ -n "$at" ] || return 1
    ln -s "${at#"$SLANG_AT.new"/}" "$SLANG_AT.new/slang" 2> /dev/null; chmod +x "$at"; mv "$SLANG_AT.new" "$SLANG_AT"; rm "$f"
}
arcilator() {   # from a release of CIRCT, 475 MB. It needs z3's library, which gets a place beside its own, so that nobody has to be root
    "$CIRCT_AT/bin/arcilator" --version > /dev/null 2>&1 && return 0
    echo "== Arcilator $CIRCT_VERSION"
    local f=$ROOT/programs/circt.tar.gz new=$CIRCT_AT.new
    mkdir -p "$ROOT/programs"
    fetch https://github.com/llvm/circt/releases/download/firtool-$CIRCT_VERSION/circt-full-shared-linux-x64.tar.gz "$f" && echo "$CIRCT_SUM  $f" | sha256sum -c --quiet || return 1
    rm -rf "$CIRCT_AT" "$new"; mkdir -p "$new/z3" && tar -xzf "$f" -C "$new" --strip-components=1 || return 1
    if ! "$new/bin/arcilator" --version > /dev/null 2>&1; then
        (cd "$new/z3" && apt-get download -q libz3-4 && dpkg -x libz3-4*.deb . && cp usr/lib/*/libz3.so.4 ../lib/) > "$ROOT/programs/circt.log" 2>&1
        "$new/bin/arcilator" --version > /dev/null 2>> "$ROOT/programs/circt.log" || { tail -3 "$ROOT/programs/circt.log"; return 1; }
    fi
    mv "$new" "$CIRCT_AT"; rm -rf "$f" "$CIRCT_AT/z3"
}
sources() {
    local r
    mkdir -p "$ROOT/src"
    for r in VeloSim velosim-frontend; do
        [ -d "$ROOT/src/$r/.git" ] && continue
        echo "== $r"
        timeout 900 git clone -q "https://github.com/jeffadickson/$r.git" "$ROOT/src/$r" || { echo "GitHub did not give out $r. Is this account allowed to read it?"; return 1; }
    done
}
settings() {   # hunter.sh and sync.sh read them. An existing file stays, because the seeds go on from there
    [ -s "$ROOT/settings" ] && return 0
    local name out n
    name=$(echo "${MACHINE:-$(hostname)}" | tr -c 'A-Za-z0-9\n' '-' | cut -c1-30); out=${OUT:-$HOME/hunter-results}
    # Seeds of its own: a billion of them for each machine, by its name and number. Jeff's PC has those from 1,000,000,000.
    n=$(( 1000 + $(echo "$name $(cat /etc/machine-id 2> /dev/null)" | cksum | cut -d' ' -f1) % 8999 ))
    mkdir -p "$out"
    cat > "$ROOT/settings" <<X
# Hunter on this machine, for hunter.sh and sync.sh. What is set in the environment counts more.
: "\${MACHINE:=$name}"            # the name on every find
: "\${FIRST:=${n}000000000}"      # the first seed. Other machines have others
: "\${OUT:=$out}"
: "\${SYNC:=${SYNC:-yes}}"        # yes: results go to GitHub. file: only into a file in OUT
: "\${NIGHT:=no}"                 # no: it runs at night too
: "\${JOBS:=$(( $(nproc) > 11 ? 6 : ($(nproc) + 1) / 2 ))}"   # designs at once while somebody uses the PC
: "\${VERILATOR:=$VERILATOR_AT/bin/verilator}"
: "\${SLANG:=$SLANG_AT/slang}"
X
}
user() {
    [ "$(id -u)" != 0 ] || { echo "not as root"; return 1; }
    mkdir -p "$ROOT/programs"
    arcilator || echo "Going on without Arcilator."
    dotnet && slang && sources && verilator && settings
}

case ${1:-all} in
check) check ;;
root) root ;;
arcilator) arcilator ;;
user) user ;;
all)
    echo "Hunter needs:"; check && { echo "Nothing is missing. Start it with $ROOT/src/VeloSim/tools/Hunter/hunter.sh"; exit 0; }
    echo; echo "Ubuntu's packages need administrator rights (sudo). About 2 GB are downloaded, from Ubuntu, Microsoft and GitHub."
    read -r -p "Install what is missing? [y/N] " a; [[ $a = [yY]* ]] || exit 1
    [ -z "$(missing_packages)" ] || sudo bash "$0" root || exit 1
    git ls-remote -q https://github.com/jeffadickson/VeloSim.git HEAD > /dev/null || { echo "Sign in to GitHub for git first, for example with 'gh auth login', and run this again."; exit 1; }
    user || { echo "It did not finish. Run it again to go on."; exit 1; }
    bad=0; check && echo "Start Hunter with $ROOT/src/VeloSim/tools/Hunter/hunter.sh" ;;
*) echo "check, root, user, arcilator or nothing"; exit 2 ;;
esac
