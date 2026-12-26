#!/usr/bin/env python3
"""Runs random designs on two simulators, or on two models of VeloSim, and reports every difference.

    run.py FROM TO [--against verilator] [--size 0.3] [--jobs 4] [--out DIR] [--seeds 5,17]

--against names one or more partners, separated by commas:
    verilator   Verilator 5.050
    verilator-O0  Verilator without its optimizer
    icarus      Icarus 12, on designs that it can read
    trace       a model that records waveforms
    save        a model that can save its state
    nofold      a model with every wire kept
    share       a model whose equal instances share their code however small it is
    check       a model that stops when skipped logic would have changed something
    groups      a checking model with made-up small groups of logic, as if learned
    groups2     the same with large groups
    O3          the optimized model
    vector      the optimized model with the vector instructions of this processor
    four        the four-state model, on designs that such models accept
Every difference is a fault of one of the two. DIR gets the designs that differ.
"""
import argparse, concurrent.futures, shutil, sys, tempfile, time
from collections import Counter
from pathlib import Path
import sim

# name: options of the generator, options of the C++ compiler, the version of the settled logic to run
MODELS = {"trace": (["--trace"], ["-O0", "-DVS_TRACE=1"], "checked"), "save": (["--save-state"], ["-O0"], "plain"),
          "nofold": (["--no-fold-wires"], ["-O0"], "checked"), "share": (["--share-code", "0"], ["-O0"], "checked"),
          "check": ([], ["-O0", "-DVELOSIM_CHECK_SETTLE"], "plain"),
          "groups": (["--random-groups", "1"], ["-O0", "-DVELOSIM_CHECK_SETTLE"], "checked"),
          "groups2": (["--random-groups", "2"], ["-O0", "-DVELOSIM_CHECK_SETTLE"], "checked"),
          "O3": ([], ["-O3"], "plain"), "vector": ([], ["-O3", "-march=native"], "plain"), "gcc": ([], ["-O3", "-march=native"], "plain"), "four": (["--four-state"], ["-O0"], "checked")}


def compare(folder, partners):
    """A list of (partner, class, detail) for the design t.sv in this folder."""
    four = "four" in partners
    failed = sim.elaborate(folder)
    if failed: return [("velosim", *failed)]
    kind, base = sim.velosim(folder, outside_clock=four)
    if kind != "ok": return [("velosim", kind, base)]
    found = []
    # A model times two versions of its settled logic while it runs. Both must agree.
    kind, plain = sim.sh(["./model"], folder / "model", sim.RUN_SECONDS, VELOSIM_SETTLE="plain")
    if kind or sim.first_difference(plain, base): found.append(("plain", "DIFFERENT", sim.first_difference(plain, base)))
    for partner in partners:
        if partner.startswith("verilator"):
            kind, text = sim.verilator(folder, *(["-O0"] if partner == "verilator-O0" else []))
            detail = kind == "ok" and sim.first_difference(base, text)
        elif partner == "icarus":
            kind, text = sim.icarus(folder)
            detail = kind == "ok" and sim.first_difference(base, text)
        else:
            options, flags, settle = MODELS[partner]
            kind, text = sim.velosim(folder, partner, options, flags, settle, outside_clock=four)
            detail = kind == "ok" and sim.first_difference(text, base)
            if partner == "share" and kind == "ok" and not detail:   # its other version reads wires in another way
                text = sim.sh(["./model"], folder / partner, sim.RUN_SECONDS, VELOSIM_SETTLE="plain")[1]
                detail = sim.first_difference(text, base)
        found.append((partner, "DIFFERENT", detail) if detail else (partner, "same" if kind == "ok" else kind, text))
    return found


def one(seed, a):
    with tempfile.TemporaryDirectory(prefix=f"seed{seed}_", dir=sim.WORK) as folder:
        folder = Path(folder)
        command = [*sim.generator(), seed, "--size", a.size, *(["--with", a.style] if a.style else []), *(["--four"] if "four" in a.partners else ["--plain"] if "icarus" in a.partners else [])]
        code, out = sim.sh(command, folder, 60)
        if code: return seed, [("generator", "failed", out)]
        (folder / "t.sv").write_text(out)
        found = compare(folder, a.partners)
        if any(kind != "same" for _, kind, _ in found):
            Path(a.out).mkdir(parents=True, exist_ok=True)
            shutil.copy(folder / "t.sv", Path(a.out) / f"s{seed}.sv")
        return seed, found


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("first", type=int); p.add_argument("last", type=int)
    p.add_argument("--seeds", help="these seeds instead of the range")
    p.add_argument("--against", default="verilator"); p.add_argument("--size", type=float, default=0.3)
    p.add_argument("--jobs", type=int, default=4); p.add_argument("--out", default="random-found")
    p.add_argument("--with", dest="style", help="kinds of code that each design should have, such as objects,buses")
    a = p.parse_args()
    a.partners = a.against.split(",")
    if unknown := set(a.partners) - set(MODELS) - {"verilator", "verilator-O0", "icarus"}: p.error(f"unknown partner {', '.join(sorted(unknown))}")
    if "four" in a.partners and len(a.partners) > 1: p.error("four needs its own designs, so run it alone")
    sim.WORK.mkdir(parents=True, exist_ok=True)
    seeds = [int(x) for x in a.seeds.split(",")] if a.seeds else range(a.first, a.last + 1)
    counts, start, different = Counter(), time.time(), False
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        for job in concurrent.futures.as_completed([pool.submit(one, seed, a) for seed in seeds]):
            seed, found = job.result()
            for partner, kind, detail in found:
                counts[f"{partner}: {kind}"] += 1
                if kind == "same": continue
                different |= kind == "DIFFERENT"
                print(seed, partner, kind, sim.brief(detail), flush=True)
    print(*(f"{name} {n}" for name, n in sorted(counts.items())), f"{time.time() - start:.0f} s", sep="; ")
    sys.exit(1 if different else 0)


if __name__ == "__main__": main()
