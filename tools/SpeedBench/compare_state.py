#!/usr/bin/env python3
"""Look for wrong results in the benchmark designs: run each one on VeloSim and on Verilator and compare everything.

    python3 -B tools/SpeedBench/compare_state.py --root ~/velosim-speed --verilator /path/to/verilator --no-fetch

Uses the folders, sources and designs of speed.py. For each design it compares
  - all text of the long program, all files it writes and the number of clock cycles,
  - at two times, the end included, the value of every register, memory element and stored wire.
VeloSim's models are the optimized ones, without waveforms: the state is read out after the step (--save-state). Wires
that the optimizer removed can't be compared. Their values show in whatever they feed.
The simulators draw different random numbers. Where results differ, VeloSim runs again with other seeds, and what changes
with the seed is reported as a note. So is the same text in another order.
With --stop-at there may not be time for all designs. Each run starts with the designs that were compared longest ago.
"""
import argparse
import concurrent.futures
import datetime
import fcntl
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from collections import Counter
from pathlib import Path

import speed
from speed import Bench, Failure, simulate

NOT_OUTPUT = {speed.CYCLES_FILE, "_execute", "trace.vcd", "state.vcd"}
FILE_NUMBER = re.compile("10{22}[01]{9}")  # Each simulator numbers the files it opens in its own way.
# Differences that both simulators may show, by design: a pattern for the full name, and the reason.
LEGAL = {
    # The debug clock is a constant 1. Verilator counts its first value as an edge, VeloSim doesn't.
    "XiangShan": r"debugModule\.debug\.dmOuter\.dmiBypass\.bar\.bypass_reg$",
    # The debug port's reset is high from the start and its clock stands still. VeloSim resets this register at time 0, and
    # so does Verilator with -O0 only.
    "HummingbirdV2-E203": r"u_sirv_jtag_dtm\.irReg$",
    # On a write, mem_access() leaves its output argument unset. Verilator passes on what lies in memory, VeloSim zeros.
    "Vortex": r"mem_rsp.*data|\.rsp_data(_in)?$|\.core_rsp_in_data$",
}
MOST = 20  # Differences listed for each design
SEEDS = range(2, 12)  # For designs that draw random numbers, whose sequence differs between the simulators


def values(path: Path) -> dict:
    """The last value of each name in a VCD file, by scope, name and width."""
    codes, scope, found, body = {}, [], {}, False
    twice = set()  # A loop's variable can have the name of one in the module.
    with open(path, encoding="utf-8", errors="replace") as file:
        for line in file:
            if body:
                kind = line[:1]
                if kind in "bBrR":
                    value, code = line.split()
                    found[code] = ("r" + repr(float(value[1:]))) if kind in "rR" else value[1:].lstrip("0") or "0"
                elif kind in "01xzXZ":
                    found[line[1:].strip()] = kind.lower()
                continue
            words = line.split()
            if not words:
                continue
            if words[0] == "$scope":
                scope.append(words[2])
            elif words[0] == "$upscope":
                scope.pop()
            elif words[0] == "$var":
                name = (".".join(scope), words[4], words[2])
                if name in codes:
                    twice.add(name)
                codes[name] = words[3]
            body = words[0] == "$enddefinitions"
    return {name: found[code] for name, code in codes.items() if code in found and name not in twice}


def printed(run) -> list:
    """The text of a run, without Verilator's own lines about $finish."""
    # Initial blocks may start in any order, RTLMeter's too.
    return sorted((l for l in run.output.splitlines() if not l.startswith("- ")), key=lambda l: not l.startswith("RTLMeter:"))


def first_time(path: Path) -> int:
    with open(path, encoding="utf-8", errors="replace") as file:
        for line in file:
            if line.startswith("#"):
                return int(line[1:])
    raise Failure("state: Verilator wrote no values")


class Comparison:
    def __init__(self, bench: Bench, seconds: float):
        self.bench, self.seconds = bench, seconds

    def run(self, design, exe, side, *args):
        folder = self.bench.work / design.name / f"state-{side}"
        return folder, simulate(exe, folder, design.long_files, [*design.long_args, *args], self.seconds * 40 + 120)

    def outputs(self, design, models) -> tuple:
        """Compare text, files and cycle count. Returns the differences and the cycles of the run."""
        # As many cycles as Verilator simulates in the given time, or the whole program.
        cycles = 1000
        while True:
            _, probe = self.run(design, models["verilator"], "verilator", f"+max_cycles={cycles}")
            if probe.cycles < cycles or probe.cpu > self.seconds * 0.5:
                break
            cycles = int(cycles * min(max(self.seconds / max(probe.cpu, 0.01), 2), 20))
        runs = {side: self.run(design, exe, side, f"+max_cycles={cycles}") for side, exe in models.items()}
        (ours_in, ours), (theirs_in, theirs) = runs["velosim"], runs["verilator"]
        found, notes = [], []
        if ours.cycles != theirs.cycles:
            found.append(f"{ours.cycles} cycles, Verilator {theirs.cycles}")

        a, b = printed(ours), printed(theirs)
        if a != b:
            at = next((n for n, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            show = [lines[at][:150] if at < len(lines) else "(end)" for lines in (a, b)]
            where = f"from line {at + 1}: {show[0]!r}, Verilator {show[1]!r}"
            if sorted(a) == sorted(b):
                notes.append(f"same text in another order {where}")
            elif self.random_text(design, models, cycles, a, b):
                notes.append(f"text depends on random numbers {where}")
            else:
                found.append(f"text differs {where}")

        def files(folder):
            return {f.relative_to(folder): f for f in sorted(folder.rglob("*"))
                    if f.is_file() and f.relative_to(folder).parts[0] not in NOT_OUTPUT}
        a, b = files(ours_in), files(theirs_in)
        found += [f"only {'VeloSim' if f in a else 'Verilator'} wrote the file {f}" for f in sorted(a.keys() ^ b.keys())]
        found += [f"the file {f} differs" for f in sorted(a.keys() & b.keys()) if a[f].read_bytes() != b[f].read_bytes()]
        return found, notes, theirs.cycles, theirs.cycles < cycles

    def random_text(self, design, models, cycles, ours, theirs) -> bool:
        """Whether other seeds explain the difference: VeloSim then prints Verilator's lines and not its own."""
        extra, missing = Counter(ours) - Counter(theirs), Counter(theirs) - Counter(ours)
        before = (extra, missing)
        for tried, seed in enumerate(SEEDS):
            if tried == 3 and (extra, missing) == before:  # Nothing here depends on the seed.
                break
            try:
                run = self.run(design, models["velosim"], "velosim", f"+verilator+seed+{seed}", f"+max_cycles={cycles}")[1]
            except Failure:
                continue
            lines = Counter(printed(run))
            extra = Counter({l: n for l, n in extra.items() if lines[l] >= ours.count(l)})
            missing = Counter({l: n for l, n in missing.items() if lines[l] < theirs.count(l)})
            if not extra and not missing:
                return True
        return False

    def stored(self, design, models, when, *args) -> dict:
        """Every stored value of VeloSim's model at a time."""
        folder = self.bench.work / design.name / "state-velosim"
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        for f in design.long_files:
            shutil.copy(f, folder)
        speed.command([models["velosim"], *design.long_args, *args, f"+state_time={when}"], folder, folder / "run.log", self.seconds * 40 + 120, what="state")
        if not (folder / "state.vcd").is_file():
            raise Failure(f"state: VeloSim's model ended before time {when}")
        found = values(folder / "state.vcd")
        (folder / "state.vcd").unlink()
        return found

    def state(self, design, models, cycles) -> dict:
        """Compare every stored value after the falling clock edge that ends a cycle."""
        folder, _ = self.run(design, models["verilator"], "verilator", "+trace", "+state", f"+max_cycles={cycles}")
        theirs = folder / "trace.vcd"
        when = first_time(theirs)
        a, b = self.stored(design, models, when), values(theirs)
        theirs.unlink()
        shared = a.keys() & b.keys()
        legal = re.compile(LEGAL.get(design.name, "$^"))

        def differs(name):
            if a[name] == b[name] or (name[2] == "32" and FILE_NUMBER.fullmatch(a[name]) and FILE_NUMBER.fullmatch(b[name])):
                return False
            return not legal.search(f"{name[0]}.{name[1]}")
        wrong = sorted(n for n in shared if differs(n))
        wrong, random = self.without_random(design, models, when, a, b, wrong)
        return {"cycles": cycles, "time": when, "compared": len(shared), "bits": sum(int(n[2]) for n in shared),
                "only_velosim": len(a) - len(shared), "only_verilator": len(b) - len(shared), "different": len(wrong), "random": random,
                "first": [f"{scope}.{name} [{width} bits]: {a[scope, name, width][:80]}, Verilator {b[scope, name, width][:80]}"
                          for scope, name, width in wrong[:MOST]]}

    def without_random(self, design, models, when, ours, theirs, wrong) -> tuple:
        """Drop the names whose differing bits all depend on random numbers. Returns the rest and how many were dropped."""
        def bits(value):
            return int(value, 2) if set(value) <= {"0", "1"} else None
        differ = {n: bits(ours[n]) ^ bits(theirs[n]) for n in wrong if None not in (bits(ours[n]), bits(theirs[n]))}
        left, moved = dict(differ), False
        for tried, seed in enumerate(SEEDS):
            if not left or (tried == 3 and not moved):  # Nothing here depends on the seed.
                break
            try:
                other = self.stored(design, models, when, f"+verilator+seed+{seed}")
            except Failure:  # The program can end earlier with other numbers.
                continue
            for name in list(left):
                value = bits(other.get(name, "x"))
                if value is None:
                    continue
                moved = moved or value != bits(ours[name])
                left[name] &= ~(value ^ bits(ours[name]))
                if not left[name]:
                    del left[name]
        rest = [n for n in wrong if n not in differ or n in left]
        return rest, len(wrong) - len(rest)

    def design(self, design) -> dict:
        start, result = time.time(), {"differences": [], "notes": [], "states": []}
        try:
            models = {"velosim": self.bench.velosim(design, False)[0], "verilator": self.bench.verilator(design, True)[0]}
            result["build"] = round(time.time() - start)
            result["differences"], result["notes"], result["cycles"], result["ended"] = self.outputs(design, models)
            last = result["cycles"] - 1 if result["ended"] else result["cycles"]
            for cycles in sorted({max(last // 10, 1), last}):
                result["states"].append(self.state(design, models, cycles))
        except (Failure, OSError, ValueError, subprocess.SubprocessError) as failure:
            result["failure"] = str(failure)[:300]
        result["seconds"] = round(time.time() - start)
        # Steps that were cut short can look like failures or like differences, for example if no other seed could be tried.
        result["out_of_time"] = speed.deadline.left() <= 1
        return result


def oldest_first(designs: list, history: dict) -> list:
    """The designs whose last turn is longest ago come first, those that never had one before all others."""
    return sorted(designs, key=lambda d: history.get(d.name, {}).get("turn", ""))


def remember(history: dict, name: str, result: dict, commits: dict, available: float) -> None:
    """Record a design's turn. One that ran out of time is tried again first, unless it had half of the time for itself."""
    if result["out_of_time"] and result["seconds"] < available / 2:
        return
    entry = history.setdefault(name, {})
    entry["turn"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    if not result["out_of_time"] and "failure" not in result:
        entry["compared"] = {"date": datetime.date.today().isoformat(), "commits": {k: commits[k] for k in ("VeloSim", "velosim-frontend")},
                             "result": verdict(result)}


def verdict(result: dict) -> str:
    if "failure" in result:
        return "not compared"
    return "different" if result["differences"] or any(s["different"] for s in result["states"]) else "same"


def report(night: dict) -> str:
    count = [verdict(r) for r in night["designs"].values()]
    lines = [f"# VeloSim against Verilator, {night['date']}", "",
             f"VeloSim `{night['commits']['VeloSim']}`, front end `{night['commits']['velosim-frontend']}`, Verilator {speed.VERILATOR_VERSION}. "
             f"{count.count('same')} designs the same, {count.count('different')} different, {count.count('not compared')} not compared, "
             f"{len(night['left_out'])} left out for lack of time.", "",
             *(line for note in night["notes"] for line in (note, "")),
             "| Design | Result | Cycles | Names compared | Bits | Only in VeloSim | Only in Verilator | Build and run |",
             "|---|---|---|---|---|---|---|---|"]
    for name, r in sorted(night["designs"].items(), key=lambda e: (["different", "not compared", "same"].index(verdict(e[1])), e[0])):
        s = r["states"][-1] if r["states"] else {}
        cells = [name, verdict(r), f"{r['cycles']:,}{'' if r['ended'] else ' (cut)'}" if "cycles" in r else "",
                 *(f"{s[k]:,}" if s else "" for k in ("compared", "bits", "only_velosim", "only_verilator")), f"{r['seconds']} s"]
        lines.append("| " + " | ".join(cells) + " |")
    lines.append("")
    if night["left_out"]:
        lines += ["## Left out for lack of time", "", "The next run starts with these.", ""]
        for name, last in sorted(night["left_out"].items()):
            lines.append(f"- {name}: " + (f"last compared {last['date']}, VeloSim `{last['commits']['VeloSim']}`, front end "
                                          f"`{last['commits']['velosim-frontend']}`: {last['result']}" if last else "never compared yet"))
        lines.append("")
    if night["without"]:
        lines += [f"Not part of this run: {', '.join(night['without'])}.", ""]
    for name, r in sorted(night["designs"].items()):
        found = [f"- not compared: {r['failure']}"] if "failure" in r else []
        found += [f"- {d}" for d in r["differences"]]
        found += [f"- note: {n}" for n in r["notes"]]
        for s in r["states"]:
            if s["random"]:
                found.append(f"- note: after {s['cycles']:,} cycles, {s['random']:,} names differ in bits that depend on random numbers")
            if s["different"]:
                found += [f"- after {s['cycles']:,} cycles, {s['different']:,} of {s['compared']:,} names differ:", *(f"  - `{d}`" for d in s["first"])]
        if found:
            lines += [f"## {name}", "", *found, ""]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path.home() / "velosim-speed", help="folder of speed.py")
    parser.add_argument("--verilator", type=Path, help="default: ROOT/verilator/bin/verilator")
    parser.add_argument("--dotnet", type=Path, default=Path.home() / ".dotnet/dotnet")
    parser.add_argument("--stop-at", metavar="HH:MM", help="be finished by this local time")
    parser.add_argument("--designs", help="only these, separated by commas")
    parser.add_argument("--without", default="", help="all but these")
    parser.add_argument("--seconds", type=float, default=10, help="how long Verilator may simulate each design, about")
    parser.add_argument("--parallel", type=int, default=2, help="designs at a time")
    parser.add_argument("--jobs", type=int, default=2, help="C++ compilers at a time per model")
    parser.add_argument("--no-fetch", action="store_true", help="use the sources in ROOT/src as they are")
    options = parser.parse_args()
    options.root = options.root.resolve()
    options.verilator = options.verilator or options.root / "verilator/bin/verilator"
    options.threads = 1
    options.root.mkdir(parents=True, exist_ok=True)
    lock = open(options.root / "lock", "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise SystemExit("A speed run is using this folder") from None
    if options.stop_at:
        speed.deadline.end = speed.stop_time(options.stop_at)
    bench = Bench(options)
    bench.state = True
    bench.work = options.root / "state-work"
    if not options.no_fetch:
        bench.fetch()
    missing = bench.fetch_open()
    designs = speed.own_designs(bench.src) + speed.open_designs(bench.src, missing) + [speed.rtlmeter_design(bench.src, n) for n in speed.RTLMETER]
    names = {d.name for d in designs}
    wanted = set(options.designs.split(",")) if options.designs else names
    without = set(options.without.split(",")) - {""}
    if unknown := (wanted | without) - names:
        raise SystemExit(f"Unknown designs: {', '.join(sorted(unknown))}")
    designs = [d for d in designs if d.name in wanted - without]
    bench.build_tools()
    bench.utilities()  # Written once, before the designs share it

    folder = options.root / "state-results"
    folder.mkdir(exist_ok=True)
    turns = folder / "turns.json"
    history = json.loads(turns.read_text()) if turns.is_file() else {}
    # What isn't finished counts as left out, also if this program is stopped from outside.
    night = {"date": datetime.date.today().isoformat(), "commits": bench.commits, "designs": {}, "notes": bench.notes,
             "left_out": {d.name: history.get(d.name, {}).get("compared") for d in designs},
             "without": sorted(names - {d.name for d in designs})}
    comparison, saving, available = Comparison(bench, options.seconds), threading.Lock(), speed.deadline.left()

    def save():
        (folder / "latest.json").write_text(json.dumps(night, indent=1))
        (folder / "latest.md").write_text(report(night))

    def one(design):
        if speed.deadline.left() <= 1:
            return
        result = comparison.design(design)
        with saving:
            remember(history, design.name, result, bench.commits, available)
            written = turns.with_suffix(".new")
            written.write_text(json.dumps(history, indent=1))
            written.replace(turns)
            if not result["out_of_time"]:
                night["designs"][design.name] = result
                del night["left_out"][design.name]
            outcome = "left out, no time left" if result["out_of_time"] else f"{verdict(result)} {result.get('failure', '')}"
            print(f"{datetime.datetime.now():%H:%M:%S} {design.name}: {outcome}", flush=True)
            save()
    save()
    with concurrent.futures.ThreadPoolExecutor(options.parallel) as pool:
        list(pool.map(one, oldest_first(designs, history)))
    print(report(night))
    if any(verdict(r) == "different" for r in night["designs"].values()):
        sys.exit(1)


if __name__ == "__main__":
    main()
