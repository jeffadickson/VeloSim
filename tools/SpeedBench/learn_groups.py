#!/usr/bin/env python3
"""Learns which logic of a design runs together, and keeps that only if it makes the model faster.

    python3 -B learn_groups.py --graph s.uhdm --groups my.groups --reader velosim_csharp_uhdm --runtime native/compiler \
        --host tools/M10Qualification/upstream_host.cpp --reader-args "--settle-reads --self-driven" \
        --cxx-args "-DVS_TIMING_LOOP=1 ..." --folder long --run-args "+iterations=20 +max_cycles=60000"

It builds a model that notes what runs, the usual one, and one with the learned groups. The last two run in turns and have to
print the same. GROUPS then holds what was learned, with a note if it wasn't faster. Give it to the reader with --groups.
GROUPS is replaced only at the end, so a failure leaves the old one. The same design and program aren't learned twice:
without --force nothing happens if GROUPS knows all logic of the design by name.

Exit codes: 0 done (or nothing to do), 1 a step failed, 3 the outputs differ.
"""
import argparse
import os
import re
import shlex
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

try:
    import resource
except ImportError:
    resource = None

LEARNED = "velosim: learned groups"


def fail(text, code=1):
    print(f"learn_groups: {text}", file=sys.stderr)
    sys.exit(code)


def checksum(text):
    value = 14695981039346656037
    for byte in text:
        value = ((value ^ byte) * 1099511628211) & (2**64 - 1)
    return b"end %016x\n" % value


def generate(options, folder, *extra):
    """Writes a model's source and returns what the reader said about groups."""
    folder.mkdir()
    done = subprocess.run([options.reader, options.graph, "Vt.h", *shlex.split(options.reader_args), *extra],
                          cwd=folder, capture_output=True, text=True)
    if done.returncode:
        fail(f"the reader failed with {done.returncode}: {done.stderr[-1000:]}")
    return done.stderr


def build(options, folder, level):
    done = subprocess.run([options.cxx, "-std=c++20", level, "-pthread", "-I.", f"-I{options.runtime}",
                           *shlex.split(options.cxx_args), options.host, "-o", "model"],
                          cwd=folder, capture_output=True, text=True)
    if done.returncode:
        fail(f"a model doesn't compile: {done.stderr[:2000]}")


def processor_time():
    """Of the programs that ran so far. Windows doesn't tell, so there it is the time of day."""
    return resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime if resource else time.perf_counter()


def run(options, folder, **settings):
    """Runs a model among copies of its input files. Returns its processor time and its output."""
    with tempfile.TemporaryDirectory(dir=folder) as work:
        if options.folder:
            shutil.copytree(options.folder, work, dirs_exist_ok=True)
        before = processor_time()
        done = subprocess.run([folder / "model", *shlex.split(options.run_args)], cwd=work, capture_output=True,
                              env={**os.environ, **settings})
        return processor_time() - before, (done.returncode, done.stdout)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("--graph", "--groups", "--reader", "--runtime", "--host"):
        parser.add_argument(name, required=True, type=lambda path: Path(path).resolve())
    parser.add_argument("--reader-args", default="")
    parser.add_argument("--cxx", default="clang++-19")
    parser.add_argument("--cxx-args", default="")
    parser.add_argument("--level", default="-O3", help="optimization of the two timed models")
    parser.add_argument("--folder", type=Path, help="input files of the program")
    parser.add_argument("--run-args", default="")
    parser.add_argument("--turns", type=int, default=9)
    parser.add_argument("--gain", type=float, default=2, help="percent that learned groups have to save")
    parser.add_argument("--force", action="store_true", help="learn again although nothing is new")
    options = parser.parse_args()

    with tempfile.TemporaryDirectory(prefix="velosim-groups-") as name:
        work = Path(name)
        if options.groups.exists() and not options.force:
            said = generate(options, work / "known", "--groups", options.groups)
            counts = re.search(r"(\d+) of (\d+) pieces known", said)
            if counts and counts[1] == counts[2]:
                print("learn_groups: nothing new in the design")
                return
        generate(options, work / "learn", "--learn-groups")
        build(options, work / "learn", "-O1")
        fresh = work / "fresh.groups"
        _, learned = run(options, work / "learn", VELOSIM_GROUPS=str(fresh))
        if not fresh.exists():
            fail("the learning run wrote no file; did it end early?")
        said = generate(options, work / "grouped", "--groups", fresh)
        if LEARNED not in said:
            reason = said.partition("velosim: usual groups, because ")[2].splitlines()
            print(f"learn_groups: usual groups stay, because {reason[0] if reason else 'the reader made no groups'}")
            faster = False
        else:
            generate(options, work / "usual")
            with ThreadPoolExecutor(2) as pool:
                list(pool.map(lambda kind: build(options, work / kind, options.level), ("usual", "grouped")))
            times = {"usual": [], "grouped": []}
            for turn in range(options.turns):
                for kind in sorted(times, reverse=turn % 2 == 0):
                    seconds, output = run(options, work / kind)
                    if output != learned:
                        fail(f"the {kind} model printed something else than the learning one. Nothing was saved.", 3)
                    times[kind].append(seconds)
            if min(times["usual"]) < 0.5:
                print("learn_groups: the program is short. One that runs for a second or more gives a better answer.")
            # The best times say most on a busy machine, and the middle ones guard against a lucky run.
            best = min(times["grouped"]) / max(min(times["usual"]), 1e-9)
            middle = statistics.median(times["grouped"]) / max(statistics.median(times["usual"]), 1e-9)
            faster = best <= 1 - options.gain / 100 and middle < 1
            print(f"learn_groups: learned groups take {best:.3f} of the usual time in the best runs, {middle:.3f} in the "
                  f"middle ones; {'kept' if faster else 'not kept'}")
        text = fresh.read_bytes()
        if not faster: # What was learned stays in the file, so that a later run sees whether the design has anything new
            head, _, lines = text[:text.rindex(b"end ")].partition(b"\n")
            text = head + b"\noff\n" + lines
            text += checksum(text)
        part = options.groups.with_name(options.groups.name + ".part")
        part.write_bytes(text)
        os.replace(part, options.groups)


if __name__ == "__main__":
    main()
