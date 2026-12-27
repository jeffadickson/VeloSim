#!/bin/bash
# Carries what Hunter finds from one machine to another, over the branch hunter-results of VeloSim, or in one file. hunter.sh runs it.
#
#     sync.sh                 as SYNC in ROOT/settings says:
#         yes     sends the finds and counts of this machine, and moves away those that were judged to be no fault of VeloSim
#         home    this machine collects: takes the finds of the others into OUT/incoming, where hunter.cpp puts them with its own, and says
#                 which ones were judged
#         file    sends nothing
#     sync.sh --from FILE     takes a results-NAME.tar.gz that somebody brought. For the machine that collects
#
# Every machine that sends also writes OUT/results-NAME.tar.gz, for when GitHub can't be used. The branch has a folder for each machine:
# NAME/status.json, log.tsv and new/SEED-PARTNER/. home/ has known.txt and judged.txt. It has nothing in common with main, and each machine
# writes only its own folder.
set -u
ROOT=${ROOT:-$HOME/velosim-random}; [ -f "$ROOT/settings" ] && . "$ROOT/settings"
OUT=${OUT:-/mnt/j/dev/hunter}; SYNC=${SYNC:-no}; MACHINE=${MACHINE:-$(hostname)}
BRANCH=${RESULTS_BRANCH:-hunter-results}; FROM=${RESULTS_FROM:-https://github.com/jeffadickson/VeloSim.git}; AT=$ROOT/results
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never WSLENV=${WSLENV:+$WSLENV:}GCM_INTERACTIVE   # no sign-in window in the background
[[ $MACHINE =~ ^[A-Za-z0-9][A-Za-z0-9-]*$ && $MACHINE != home ]] || { echo "bad name: $MACHINE"; exit 2; }
exec 8> "$ROOT/sync.lock"; flock -n 8 || exit 0
g() { timeout 120 git -C "$AT" -c user.name="Hunter on $MACHINE" -c user.email=hunter@localhost -c gc.auto=0 "$@"; }

take() {   # the finds in a folder of machines that were not taken yet. Only the files that a find has, of a sane size
    local d f name m
    for d in "$1"/*/new/*/; do
        d=${d%/}; [ -f "$d/about.txt" ] && [ -f "$d/t.sv" ] || continue
        m=$(basename "$(dirname "$(dirname "$d")")"); name=$m-$(basename "$d")
        [[ $name =~ ^[A-Za-z0-9-]+$ && $m != home && $m != "$MACHINE" ]] || continue
        grep -qxF "$name" "$OUT/taken.txt" 2> /dev/null && continue
        rm -rf "$OUT/incoming/$name.part"; mkdir -p "$OUT/incoming/$name.part"
        for f in about.txt t.sv small.sv first.txt; do [ -f "$d/$f" ] && [ ! -L "$d/$f" ] && [ "$(stat -c %s "$d/$f")" -lt 2000000 ] && cp "$d/$f" "$OUT/incoming/$name.part/"; done
        mv "$OUT/incoming/$name.part" "$OUT/incoming/$name" && echo "$name" >> "$OUT/taken.txt" && echo "took $name"
    done
    mkdir -p "$OUT/machines"; for f in "$1"/*/status.json; do m=$(basename "$(dirname "$f")"); [ -f "$f" ] && [[ $m =~ ^[A-Za-z0-9-]+$ ]] && cp "$f" "$OUT/machines/$m.json"; done
}
own() {   # what this machine sends, into the folder $1
    local d f
    rm -rf "$1"; mkdir -p "$1/new"
    for f in status.json log.tsv; do [ -f "$OUT/$f" ] && cp "$OUT/$f" "$1/"; done
    for d in "$OUT"/new/*/; do
        [ -f "$d/about.txt" ] && [ "$(du -sk "$d" | cut -f1)" -lt 4000 ] || continue
        mkdir -p "$1/new/$(basename "$d")"
        for f in about.txt t.sv small.sv first.txt since.txt; do [ -f "$d/$f" ] && cp "$d/$f" "$1/new/$(basename "$d")/"; done
    done
}
judged() {   # taken, and neither open, waiting nor fixed: a fault of another program, or one that was known
    local n; for n in $(cat "$OUT/taken.txt" 2> /dev/null); do [ -e "$OUT/new/$n" ] || [ -e "$OUT/incoming/$n" ] || [ -e "$OUT/done/$n" ] || echo "$n"; done
}
newest() {   # the branch as it is on GitHub, or an empty one if there is none
    [ -d "$AT/.git" ] || { rm -rf "$AT"; mkdir -p "$AT" && git -C "$AT" init -q -b work && git -C "$AT" remote add origin "$FROM"; } || return 1
    local there; there=$(g ls-remote origin "refs/heads/$BRANCH") || return 1
    if [ -n "$there" ]; then g fetch -q --depth 1 origin "refs/heads/$BRANCH" && g checkout -q -f --detach FETCH_HEAD && g clean -qfd
    else
        g checkout -q --orphan "first$$" && printf '%s\n' "# Results of Hunter" "" "Each folder is a machine that runs Hunter, written by \`tools/Hunter/sync.sh\`. This branch is never merged." > "$AT/README.md"
    fi
}
send() {   # 1 if it could not
    local try
    for try in 1 2 3; do
        newest || return 1
        if [ "$SYNC" = home ]; then
            take "$AT"; mkdir -p "$AT/home"; judged > "$AT/home/judged.txt"; [ -f "$OUT/known.txt" ] && cp "$OUT/known.txt" "$AT/home/"
        else
            [ -f "$AT/home/known.txt" ] && ! cmp -s "$AT/home/known.txt" "$OUT/known.txt" && cp "$AT/home/known.txt" "$OUT/known.txt"
            while read -r n; do   # not a fault of VeloSim, so it is no new failure here either
                n=${n#"$MACHINE"-}; [[ $n =~ ^[0-9][A-Za-z0-9-]*$ && -d $OUT/new/$n ]] && mkdir -p "$OUT/dropped" && rm -rf "$OUT/dropped/$n" && mv "$OUT/new/$n" "$OUT/dropped/$n" && echo "judged: $n"
            done < <(grep "^$MACHINE-" "$AT/home/judged.txt" 2> /dev/null)
            own "$AT/$MACHINE"
        fi
        g add -A
        # The counts change all the time. They alone are worth a commit every three hours.
        if g diff --cached --quiet; then return 0; fi
        if ! g diff --cached --name-only | grep -qvE '/(status\.json|log\.tsv)$' && [ $(( $(date +%s) - $(cat "$ROOT/sent" 2> /dev/null || echo 0) )) -lt 10800 ]; then return 0; fi
        g commit -q -m "Hunter: $MACHINE" && g push -q origin "HEAD:refs/heads/$BRANCH" && { date +%s > "$ROOT/sent"; return 0; }
        sleep $((try * 5))   # another machine was quicker
    done
    return 1
}

if [ "${1:-}" = --from ]; then
    [ "$SYNC" = home ] || { echo "only for the machine that collects"; exit 2; }
    d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
    tar -xzf "$2" -C "$d" --no-same-owner && take "$d"; exit
fi
mkdir -p "$OUT/new"
case $SYNC in yes|file) own "$ROOT/for-file/$MACHINE"; tar -czf "$OUT/results-$MACHINE.tar.gz.new" -C "$ROOT/for-file" "$MACHINE" && mv "$OUT/results-$MACHINE.tar.gz.new" "$OUT/results-$MACHINE.tar.gz" ;; esac
case $SYNC in yes|home) send || { echo "could not reach GitHub, or it refused"; exit 1; } ;; esac
exit 0
