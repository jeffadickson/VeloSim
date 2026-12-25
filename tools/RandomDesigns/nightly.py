#!/usr/bin/env python3
"""Runs new random designs for a limited time and sorts every difference by whose fault it is.

    nightly.py [--minutes 6] [--jobs N] [--first SEED] [--out random-nightly]

Each design runs on VeloSim and Verilator, and on one more kind of VeloSim model, which changes from seed to seed. Every fifth
design compares a four-state with a two-state model instead. The seeds follow from the date, so each night has its own.
Every finding is printed with its seed, in one of these groups:

    VELOSIM    VeloSim's fault for certain: it crashes, writes C++ that doesn't compile, or two of its models differ
    CHECK      VeloSim and Verilator differ, or only VeloSim refuses the design or takes too long. Read the design and the standard
    VERILATOR  Verilator's fault for certain: without its optimizer it gives VeloSim's result
    REFUSED    Verilator refuses the design or can't build it, or a four-state model refuses it. Only counted

About 3 of 1,000 designs end in CHECK because of known faults in how Verilator 5.050 reads types and shifts (see README.md).
The exit code is 1 if there is a VELOSIM or CHECK, 2 if nothing ran, and otherwise 0. OUT gets those designs and summary.txt.
"""
import argparse, concurrent.futures, datetime, os, shutil, sys, tempfile, time
from collections import Counter
from pathlib import Path
import run, sim

OWN = ["trace", "save", "check", "nofold"]
CERTAIN = {"front end crashed", "generator crashed", "bad C++", "model crashed", "model failed", "DIFFERENT"}


def judge(folder, seed):
    """A list of (group, text) for the design t.sv in this folder."""
    four = seed % 5 == 0
    found = run.compare(folder, ["four"] if four else ["share" if seed % 5 == 1 else OWN[seed // 5 % len(OWN)]])
    out = []
    for partner, kind, detail in found:
        if kind == "same": continue
        where = "" if partner == "velosim" else f"{partner} model: "
        if kind in CERTAIN: out.append(("VELOSIM", f"{where}{kind} {sim.brief(detail)}"))
        elif four and partner == "four": out.append(("REFUSED", "four-state model"))
        else: out.append(("CHECK", f"{where}{kind} {sim.brief(detail)}"))
    if four: return out
    kind, text = sim.verilator(folder)
    if kind != "ok":
        refused = [("REFUSED", kind)]
        return refused if out and out[0][0] == "CHECK" else out + refused   # neither accepts it
    if found[0][0] == "velosim": return out
    base = sim.sh(["./model"], folder / "model", 30, VELOSIM_SETTLE="checked")[1]
    if detail := sim.first_difference(base, text):
        kind, plain = sim.verilator(folder, "-O0")
        agrees = kind == "ok" and not sim.first_difference(base, plain)
        out.append(("VERILATOR" if agrees else "CHECK", f"VeloSim differs from Verilator, {detail}"))
    return out


def one(seed, a, end):
    if time.time() > end: return seed, None
    with tempfile.TemporaryDirectory(prefix=f"seed{seed}_", dir=sim.WORK) as folder:
        folder = Path(folder)
        size = a.size * (3 if seed % 5 == 1 else 1)   # small designs rarely have equal instances
        command = [sys.executable, Path(__file__).parent / "gen.py", seed, "--size", size, *(["--four"] if seed % 5 == 0 else [])]
        code, text = sim.sh(command, folder, 60)
        if code: return seed, [("CHECK", f"gen.py failed: {sim.brief(text)}")]
        (folder / "t.sv").write_text(text)
        out = judge(folder, seed)
        if any(group in ("VELOSIM", "CHECK") for group, _ in out): shutil.copy(folder / "t.sv", Path(a.out) / f"s{seed}.sv")
        return seed, out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--minutes", type=float, default=6, help="start no design after this time. The last ones take a few seconds more")
    p.add_argument("--jobs", type=int, default=os.cpu_count()); p.add_argument("--size", type=float, default=0.3)
    p.add_argument("--first", type=int, default=(datetime.date.today() - datetime.date(2025, 1, 1)).days * 100_000)
    p.add_argument("--count", type=int, default=99_999, help="at most this many designs"); p.add_argument("--out", default="random-nightly")
    a = p.parse_args()
    for name in ("VFE", "READER"):
        if not Path(getattr(sim, name) or "missing").exists(): p.error(f"set {name} in the environment")
    if not shutil.which(sim.VERILATOR): p.error("set VERILATOR in the environment")
    Path(a.out).mkdir(parents=True, exist_ok=True)
    sim.WORK.mkdir(parents=True, exist_ok=True)
    start, counts, lines, done = time.time(), Counter(), [], 0
    end = start + a.minutes * 60

    def say(text):
        print(text, flush=True)
        lines.append(text)

    seeds = iter(range(a.first, a.first + a.count))
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        waiting = {pool.submit(one, seed, a, end) for _, seed in zip(range(a.jobs * 2), seeds)}
        while waiting:
            ready, waiting = concurrent.futures.wait(waiting, return_when=concurrent.futures.FIRST_COMPLETED)
            for job in ready:
                seed, out = job.result()
                if out is None: continue
                done += 1
                counts["agree"] += not out
                for group in {group for group, _ in out}: counts[group] += 1
                for group, text in out:
                    if group != "REFUSED": say(f"{group} seed {seed}: {text}")
                if time.time() < end and (seed := next(seeds, None)) is not None: waiting.add(pool.submit(one, seed, a, end))
    say(f"{done} random designs from seed {a.first} in {time.time() - start:.0f} s: {counts['agree']} agree, {counts['VELOSIM']} VeloSim's fault, "
        f"{counts['CHECK']} to check, {counts['VERILATOR']} Verilator's fault, {counts['REFUSED']} refused")
    (Path(a.out) / "summary.txt").write_text("\n".join(lines) + "\n")
    sys.exit(2 if not done else 1 if counts["VELOSIM"] or counts["CHECK"] else 0)


if __name__ == "__main__": main()
