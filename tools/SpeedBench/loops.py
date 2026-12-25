#!/usr/bin/env python3
"""Fails when a benchmark design gets a settle loop that it didn't have, or a larger one.

    python3 -B tools/SpeedBench/loops.py READER FOLDER [--jobs N] [--designs A,B] [--record]

READER is velosim_csharp_uhdm. FOLDER holds one folder for each design with its elaborated graph, s.uhdm or s.uhdm.gz.
loops.json has the number of statements in each loop that is known. When a loop shrinks or goes away, write the new
numbers with --record, so that it can't come back. A larger number there needs a reason in the commit.
"""

import argparse
import concurrent.futures
import gzip
import json
import re
import resource
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

LIMITS = Path(__file__).resolve().with_name("loops.json")
SIZE = re.compile(r"^ +VeloSim, statements in a settle loop +(\d+)$", re.M)
TEXT = re.compile(r"^  (\d+ statements, .*)$", re.M)


def read(report: str) -> tuple:
    """The sizes of the loops in a statistics report, the largest first, and a line about each."""
    if "VeloSim, settle loops" not in report:
        raise ValueError("the statistics report doesn't count settle loops")
    return sorted(map(int, SIZE.findall(report)), reverse=True), TEXT.findall(report)


def grown(sizes: list, limits: list) -> list:
    """The places of the loops that are new or larger than before."""
    limits = sorted(limits, reverse=True)
    return [n for n, size in enumerate(sizes) if n >= len(limits) or size > limits[n]]


def problem(name: str, report: str, limits: dict) -> str:
    """What is wrong with the loops of a design, or nothing. A design without an entry isn't checked."""
    if name not in limits:
        return ""
    sizes, lines = read(report)
    return "; ".join(f"new or larger settle loop: {lines[n]}" for n in grown(sizes, limits[name]))


def generate(reader: Path, folder: Path) -> str:
    with tempfile.TemporaryDirectory() as out:
        graph = folder / "s.uhdm"
        if not graph.is_file():
            graph = Path(out) / "s.uhdm"
            with gzip.open(folder / "s.uhdm.gz") as packed, open(graph, "wb") as plain:
                shutil.copyfileobj(packed, plain)
        run = subprocess.run([reader, graph, f"{out}/Vt.h", "--settle-reads", "--self-driven", "--stats", f"{out}/stats"],
                             capture_output=True, text=True, errors="replace",
                             preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_STACK, (resource.RLIM_INFINITY,) * 2))
        if run.returncode:
            raise RuntimeError(f"the reader stopped with {run.returncode}: {run.stderr[-300:]}")
        return (Path(out) / "stats").read_text()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reader", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--designs", help="only these, separated by commas")
    parser.add_argument("--record", action="store_true", help="save what is found as the new limits")
    options = parser.parse_args()
    limits = json.loads(LIMITS.read_text())
    names = options.designs.split(",") if options.designs else sorted(
        f.name for f in options.folder.iterdir() if (f / "s.uhdm").is_file() or (f / "s.uhdm.gz").is_file())
    failed = [f"{name}: no graph in {options.folder}" for name in limits if not options.designs and name not in names]
    with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
        for name, report in [(n, pool.submit(generate, options.reader.resolve(), options.folder / n)) for n in names]:
            try:
                sizes, _ = read(report.result())
                wrong = "" if options.record else problem(name, report.result(), limits)
                if options.record:
                    limits[name] = sizes
            except (OSError, RuntimeError, ValueError) as error:
                sizes, wrong = [], str(error)
            print(f"{name}: {wrong or ', '.join(map(str, sizes)) or 'no loop'}", flush=True)
            if wrong:
                failed.append(f"{name}: {wrong}")
    if options.record:
        LIMITS.write_text("{\n" + ",\n".join(f" {json.dumps(n)}: {json.dumps(limits[n])}" for n in sorted(limits)) + "\n}\n")
    if failed:
        sys.exit(f"{len(failed)} failed")


if __name__ == "__main__":
    main()
