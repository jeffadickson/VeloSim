#!/usr/bin/env python3
"""Time VeloSim against Verilator on real designs. See README.md in this folder.

Every design is built by both simulators from the same sources, with the same C++ compiler and options, as a
two-state model with the same number of threads. The score is simulated clock cycles per second of processor time,
without start-up. A design that VeloSim can't build or run stays in the report as a failure with its reason.
"""
import argparse
import collections
import concurrent.futures
import dataclasses
import datetime
import fcntl
import gzip
import hashlib
import json
import os
import platform
import re
import resource
import shutil
import signal
import statistics
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

import yaml

import attention
import loops

HERE = Path(__file__).resolve().parent
VERILATOR_VERSION = "5.050"
RESULTS_REPOSITORY = "https://github.com/jeffadickson/VeloSim"
RESULTS_BRANCH = "speed-results"  # The only branch this script ever writes to.
SOURCES = {  # name: (address, commit, or None for the newest main)
    "VeloSim": ("https://github.com/jeffadickson/VeloSim", None),
    "velosim-frontend": ("https://github.com/jeffadickson/velosim-frontend", None),
    "RailwayForge": ("https://github.com/jeffadickson/RailwayForge", None),
    "rtlmeter": ("https://github.com/verilator/rtlmeter", "17db338"),
    "picorv32": ("https://github.com/YosysHQ/picorv32", "ef203c2"),
}
OPEN = yaml.safe_load((HERE / "designs/open/designs.yaml").read_text())
KNOWN_WAVES = yaml.safe_load((HERE / "known_waves.yaml").read_text()) or {}
CXX = "clang++-19"
CXX_OPTIONS = ["-O3", "-fvectorize", "-fslp-vectorize"]  # For both simulators.
# Line numbers for the hot spots. They go into separate sections: the machine code stays the same.
LINE_NUMBERS = "-gline-tables-only"
FOUR_STATE_MARK = re.compile(r"velosim_lv\.hpp|vsim_rt::Lv<")
# VeloSim's note in a model: only logic whose inputs changed, or all logic after each change and the reason for that.
SKIP_NOTE = re.compile(r"^\s*// Recalculates (?:(only) logic|all logic after each change: (.*?)\.?$)", re.MULTILINE)
# A timing counts as uncertain above these: processors used by other programs, percent of Windows in use, and the
# fastest run against the slowest.
BUSY_PROCESSORS, BUSY_WINDOWS, UNSTEADY = 0.3, 15, 1.15
SLOWER = 0.93  # A design whose speed against Verilator fell below this share of the last night's is listed.
MOST_OUTPUT = 50_000_000  # Characters read from a wavediff
MOST_ELEMENTS = 2048  # Verilator writes code for each element of a memory in a waveform, so compare_state.py skips larger ones.
KEPT_NIGHTS = 5  # Nights whose waveforms stay on disk when the two wavediffs disagree.
CYCLES_FILE = "_rtlmeter_cycles.txt"
LIMITS = {"elaborate": 300, "generate": 600, "compile": 2400, "verilate": 900, "check": 150}  # seconds


@dataclasses.dataclass
class Design:
    name: str
    top: str
    clock: str
    sources: list
    program: str
    core: bool = False  # Built and timed first, together.
    nightly: bool = False  # Timed every night after the core set.
    includes: list = dataclasses.field(default_factory=list)
    defines: dict = dataclasses.field(default_factory=dict)
    cpp: list = dataclasses.field(default_factory=list)
    cpp_includes: list = dataclasses.field(default_factory=list)
    velosim_defines: dict = dataclasses.field(default_factory=dict)
    options: list = dataclasses.field(default_factory=list)  # Verilator's spelling
    long_args: list = dataclasses.field(default_factory=list)
    long_files: list = dataclasses.field(default_factory=list)
    long_cycles: int = 0  # Length of a timed run, the same for both simulators. 0: as long as --seconds asks for.
    check_args: list = dataclasses.field(default_factory=list)
    check_files: list = dataclasses.field(default_factory=list)
    check_script: Path | None = None
    wave_cycles: int = 2000


class Failure(Exception):
    """A step that a design didn't get through. The text goes into the report."""


# ---------------------------------------------------------------- designs

def own_designs(src: Path) -> list:
    designs = HERE / "designs"
    result = []
    for name, file, program in (
            ("FIR-direct", "fir.sv", "64 taps, 1 channel"), ("FIR-bank", "fir.sv", "32 taps, 16 channels"),
            ("FFT-stream", "fft.sv", "1024 points, 1 sample per clock"),
            ("FFT-parallel", "fft.sv", "64 points, 1 block per clock")):
        top = name.lower().replace("-", "_") + "_tb"
        result.append(Design(name, top, top + ".clk", [designs / file], program, core=True,
                             check_args=["+samples=20000"]))
    result.append(Design("RV32I", "rv32i_tb", "rv32i_tb.clk",
                         [designs / "rv32i_tb.sv", src / "VeloSim/examples/rv32i_core.sv"], "Fibonacci loop", core=True,
                         check_args=["+loops=5000"]))
    # The case checks stop PicoRV32 in VeloSim at time 0 (known bug), so both simulators leave them out.
    result.append(Design("PicoRV32", "picorv32_tb", "picorv32_tb.clk",
                         [designs / "picorv32_tb.v", src / "picorv32/picorv32.v"], "Dhrystone", core=True,
                         options=["--no-assert-case"], long_files=[designs / "dhry.hex"],
                         check_args=["+iterations=100"], check_files=[designs / "dhry.hex"]))
    return result


def open_designs(src: Path, missing: set) -> list:
    """The designs in designs/open/designs.yaml. Without its repositories a design has no sources and is left out."""
    folder = HERE / "designs/open"

    def files(text):
        group, found = src, []
        for line in (text or "").splitlines():
            if line.endswith(":"):
                group = src / line[:-1]
            else:
                found += [group / name for name in line.split()]
        return found
    result = []
    for name, d in OPEN["designs"].items():
        sources, includes = files(d.get("sources")), files(d.get("includes"))
        if any(f.relative_to(src).parts[0] in missing for f in [*sources, *includes]):
            continue
        extra = [folder / d["file"]] if "file" in d else []
        # Both simulators leave out the case checks, as for PicoRV32.
        result.append(Design(name, d["top"], f"{d['top']}.{d['clock']}", [*sources, folder / (d["top"] + ".sv")],
                             d["program"], nightly=True, includes=includes,
                             defines=dict.fromkeys(d.get("defines", []), 1), options=["--no-assert-case"],
                             long_files=extra, check_args=[d["check"]], check_files=extra))
    return result


# RTLMeter design: (configuration, long program, timed every night)
RTLMETER = {
    "Servant": ("serv", "cmark", True),
    "VeeR-EH1": ("default", "cmark", True),
    "XuanTie-E902": ("default", "cmark", True),
    "HummingbirdV2-E203": ("nodelay", "cmark", False),
    "VeeR-EL2": ("default", "cmark", False),
    "VeeR-EH2": ("default", "cmark", False),
    "XuanTie-E906": ("default", "cmark", False),
    "XuanTie-C906": ("default", "cmark", False),
    "Vortex": ("mini", "sgemm", False),
    "Caliptra": ("default", "sha3", False),
    "NVDLA": ("default", "conv", False),
    "BlackParrot": ("1x1", "cmark", False),
    "HammerBlade": ("2x1", "amoadd", False),
    "OpenPiton": ("1x1", "dhry", False),
    "OpenTitan": ("default", "cmark", False),
    "XuanTie-C910": ("default", "cmark", False),
    "XiangShan": ("mini-chisel6", "cmark", False),
}
# Test benches that choose at random what they do. The simulators' random sequences differ, so they get a seed for which
# all their models choose the same, also those that write waveforms. Caliptra's decides whether to stop at the boot
# breakpoint, and prints other text if it does.
SEEDS = {"Caliptra": 50}
# Giants that are timed every night all the same, and the cycles of a timed run.
GIANTS = {"XiangShan": 25000}
WAVES_EVERY = 4  # Nights between two comparisons of a giant's waveforms, which need another long build.


def rtlmeter_design(src: Path, name: str) -> Design:
    config, program, core = RTLMETER[name]
    folder = src / "rtlmeter/designs" / name
    data = yaml.safe_load((folder / "descriptor.yaml").read_text())
    chosen = (data.get("configurations") or {}).get(config) or {}
    parts = [data.get("compile") or {}, chosen.get("compile") or {}]

    def gather(section, key):
        return [item for part in section for item in part.get(key) or []]

    def last(section, key):
        return next((part[key] for part in reversed(section) if part.get(key) is not None), None)

    def test(which):
        runs = [data.get("execute") or {}, chosen.get("execute") or {}]
        section = [part for run in runs for part in (run.get("common"), (run.get("tests") or {}).get(which)) if part]
        return gather(section, "args"), [folder / f for f in gather(section, "files")], last(section, "postHook")

    # Some designs choose code by the names that Verilator defines. Both simulators must read the same code.
    shared = {"VERILATOR": 1, "verilator": 1, "VERILATOR_TIMING": 1}
    long_args, long_files, _ = test(program)
    check_args, check_files, script = test("hello")
    if name in SEEDS:
        for args in (long_args, check_args):
            args.append(f"+verilator+seed+{SEEDS[name]}")
    return Design(name, last(parts, "topModule"), last(parts, "mainClock"),
                  [folder / f for f in gather(parts, "verilogSourceFiles")], program, core, name in GIANTS,
                  includes=[folder / f for f in gather(parts, "verilogIncludeFiles")],
                  defines={k: v for part in parts for k, v in (part.get("verilogDefines") or {}).items()},
                  cpp=[folder / f for f in gather(parts, "cppSourceFiles")],
                  cpp_includes=[folder / f for f in gather(parts, "cppIncludeFiles")],
                  velosim_defines=shared, options=[str(o) for o in gather(parts, "verilatorArgs")], long_args=long_args, long_files=long_files,
                  long_cycles=GIANTS.get(name, 0),
                  check_args=check_args, check_files=check_files, check_script=folder / script if script else None)


# ---------------------------------------------------------------- running programs

running = set()
running_lock = threading.Lock()


def command(args, cwd, log: Path, limit: float, env=None, what="command"):
    """Run a build step in its own process group, with a time limit. The output goes to a file."""
    limit = min(limit, deadline.left())
    if limit <= 0:
        raise Failure(f"{what}: no time left tonight")
    log.parent.mkdir(parents=True, exist_ok=True)
    with open(log, "wb") as out:
        process = subprocess.Popen([str(a) for a in args], cwd=cwd, stdin=subprocess.DEVNULL, stdout=out,
                                   stderr=subprocess.STDOUT, env=env, start_new_session=True)
        with running_lock:
            running.add(process.pid)
        try:
            status = process.wait(timeout=limit)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
            late = deadline.left() <= 1
            raise Failure(f"{what}: " + ("no time left tonight" if late else f"stopped after {limit:.0f} s")) from None
        finally:
            with running_lock:
                running.discard(process.pid)
    if status:
        raise Failure(f"{what}: {reason(log, status)}")


def reason(log: Path, status: int) -> str:
    """The line of a log that says why a step failed."""
    lines = [l.strip() for l in log.read_text(errors="replace").splitlines() if l.strip()]
    wanted = next((l for l in lines if re.search(r"VSIM_UNSUPPORTED|error[: ]|%Error|exception|Assertion", l, re.I)),
                  lines[-1] if lines else "no output")
    crash = f"crashed ({signal.Signals(-status).name}): " if status < 0 else ""
    return crash + wanted[:300]


class Deadline:
    def __init__(self):
        self.end = None

    def left(self) -> float:
        return float("inf") if self.end is None else self.end - time.time()


deadline = Deadline()


@dataclasses.dataclass
class Run:
    cpu: float
    wall: float
    cycles: int
    status: int
    output: str


def simulate(exe: Path, folder: Path, files, args, limit: float, env=None) -> Run:
    """Run a model once in a fresh folder and count the cycles it simulated."""
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    for f in files:
        shutil.copy(f, folder)
    log = folder / "_execute/stdout.log"  # Where RTLMeter's checks look for it.
    log.parent.mkdir()
    limit = min(limit, deadline.left())
    if limit <= 0:
        raise Failure("run: no time left tonight")
    with open(log, "wb") as out:
        start = time.perf_counter()
        process = subprocess.Popen([str(exe), *args], cwd=folder, stdin=subprocess.DEVNULL, stdout=out,
                                   stderr=subprocess.STDOUT, start_new_session=True, env=env)
        stopped = threading.Event()

        def stop():
            stopped.set()
            os.killpg(process.pid, signal.SIGKILL)
        timer = threading.Timer(limit, stop)
        timer.start()
        _, status, usage = os.wait4(process.pid, 0)
        timer.cancel()
        wall = time.perf_counter() - start
        process.returncode = os.waitstatus_to_exitcode(status)
    if stopped.is_set():
        raise Failure("run: " + ("no time left tonight" if deadline.left() <= 1 else f"not finished after {limit:.0f} s"))
    output = log.read_text(errors="replace")
    counted = folder / CYCLES_FILE
    if process.returncode or not counted.is_file():
        raise Failure("run: " + reason(log, process.returncode))
    return Run(usage.ru_utime + usage.ru_stime, wall, int(counted.read_text()), process.returncode, output)


# ---------------------------------------------------------------- other programs on the machine

def processor_seconds() -> float:
    """Processor time that all programs have used since the start, and time that a host took from this machine."""
    fields = list(map(int, Path("/proc/stat").read_text().split("\n", 1)[0].split()[1:9]))
    return (sum(fields) - fields[3] - fields[4]) / os.sysconf("SC_CLK_TCK")  # Without idle and waiting for disks


def own_seconds() -> float:
    used = [resource.getrusage(who) for who in (resource.RUSAGE_SELF, resource.RUSAGE_CHILDREN)]
    return sum(u.ru_utime + u.ru_stime for u in used)


def windows_load() -> float | None:
    """How busy Windows is, in percent. Under WSL its programs don't show in /proc."""
    shell = Path("/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe")
    try:
        done = subprocess.run([str(shell), "-NoProfile", "-NonInteractive", "-Command",
                               "(Get-CimInstance Win32_Processor | Measure-Object LoadPercentage -Average).Average"],
                              stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=30, cwd="/")
        return float(done.stdout.strip().replace(",", "."))
    except (OSError, ValueError, subprocess.SubprocessError):
        return None


class Load:
    """What other programs do while a design is timed. Windows is asked before, between the runs and after, when
    no model runs."""

    def __init__(self):
        self.found = {"before": round(os.getloadavg()[0], 2), "windows_before": windows_load(), "windows_between": []}
        self.start = time.perf_counter(), processor_seconds(), own_seconds()

    def between(self):
        if self.found["windows_before"] is not None and (busy := windows_load()) is not None:
            self.found["windows_between"].append(busy)

    def end(self) -> dict:
        wall, everyone, own = (now - then for now, then in
                               zip((time.perf_counter(), processor_seconds(), own_seconds()), self.start))
        self.found["others"] = round(max(everyone - own, 0) / wall, 2)  # In processors
        self.found["windows_after"] = windows_load()
        return self.found


def disturbances(design: dict) -> list:
    """Why the timings of a design can't be trusted, if anything speaks against them."""
    load, found = design.get("load", {}), []
    if load.get("others", 0) > BUSY_PROCESSORS:
        found.append(f"other programs used {load['others']:.1f} processors during the runs")
    for when in ("before", "after"):
        if (load.get(f"windows_{when}") or 0) > BUSY_WINDOWS:
            found.append(f"Windows was {load[f'windows_{when}']:.0f}% busy {when} the runs")
    between = load.get("windows_between") or [0]
    if max(between) > BUSY_WINDOWS:
        found.append(f"Windows was up to {max(between):.0f}% busy between the runs")
    for who, name in (("VeloSim", "velosim"), ("Verilator", "verilator")):
        s = design["speed"][name]
        if s["fastest"] > UNSTEADY * s["slowest"]:
            found.append(f"{who}'s runs went from {speed(s['slowest'])} to {speed(s['fastest'])}")
        if s["too_short"]:
            found.append(f"{who}'s program ends after {s['seconds']} s, too short to time well")
    return found


# ---------------------------------------------------------------- waveforms

def share_signals(first: Path, second: Path) -> tuple:
    """Reduce two VCD files to the signals that both have, because wavediff wants the same names on each side.

    The simulators name loop variables and unpacked arrays differently, and Verilator leaves out names that start
    with two underscores. Values get all their digits, because VeloSim writes b0 where Verilator writes b00000000.
    Returns the number of shared signals and the numbers that only one side has.
    """
    def signals(path):
        found, scope = {}, []
        with open(path, encoding="utf-8", errors="replace") as file:
            for line in file:
                words = line.split()
                if not words:
                    continue
                if words[0] == "$scope":
                    scope.append(words[2])
                elif words[0] == "$upscope":
                    scope.pop()
                elif words[0] == "$var":
                    found[(".".join(scope), words[4], words[2])] = words[3]
                elif words[0] == "$enddefinitions":
                    break
        return found

    def pad(value, width):
        digits = value[1:]
        fill = digits[0].lower() if digits[:1] in tuple("xXzZ") else "0"
        return "b" + digits.rjust(width, fill)

    def reduce(path, keep, found):
        widths = {found[name]: int(name[2]) for name in keep}
        scope, body = [], False
        small = path.with_suffix(".small")
        with open(path, encoding="utf-8", errors="replace") as file, open(small, "w", encoding="utf-8") as out:
            for line in file:
                if body:
                    first_letter = line[:1]
                    if first_letter in tuple("bB"):
                        value, code = line.split()
                        if code in widths:
                            out.write(f"{pad(value, widths[code])} {code}\n")
                        continue
                    code = (line[1:].strip() if first_letter in tuple("01xzXZ")
                            else line.split()[-1] if first_letter in tuple("rRsS") else None)
                    if code is None or code in widths:
                        out.write(line)
                    continue
                words = line.split()
                if words and words[0] == "$scope":
                    scope.append(words[2])
                elif words and words[0] == "$upscope":
                    scope.pop()
                elif words and words[0] == "$var":
                    if (".".join(scope), words[4], words[2]) not in keep:
                        continue
                    # One simulator writes the range of a one-bit parameter and the other doesn't.
                    bits = f" [{int(words[2]) - 1}:0]" if int(words[2]) > 1 and words[1] != "real" else ""
                    line = f"{' '.join(words[:5])}{bits} $end\n"
                body = bool(words) and words[0] == "$enddefinitions"
                out.write(line)
        small.replace(path)

    a, b = signals(first), signals(second)
    keep = a.keys() & b.keys()
    reduce(first, keep, a)
    reduce(second, keep, b)
    return len(keep), (len(a) - len(keep), len(b) - len(keep))


FILE_NUMBERS = re.compile(r" 10{22}[01]{9} != 10{22}[01]{9}$")  # Each simulator numbers the files it opens in its own way.


DUPLICATES = re.compile(r"^Duplicate values in (.*): (\d+)$", re.MULTILINE)


def known_differences(design: str) -> list:
    """The signals in known_waves.yaml that may differ in this design: a pattern for the name, the first and the last time."""
    return [(re.compile(k["signal"]), k.get("from", 0), k.get("until", float("inf"))) for k in KNOWN_WAVES.get(design, [])]


def judge(tool: Path, first: Path, second: Path, known=()) -> tuple:
    """What one wavediff says about two waveforms, apart from known differences, and the start of what it printed."""
    def is_known(line):
        time_, _, rest = line.partition(" ")
        name = rest.split(" ", 1)[0]
        return time_.isdigit() and any(
            first_ <= int(time_) <= last and signal.fullmatch(name) for signal, first_, last in known)
    start = time.perf_counter()
    lines, count, printed, late = [], 0, 0, threading.Event()
    with tempfile.TemporaryFile("w+", errors="replace") as errors:
        process = subprocess.Popen([str(tool), "--no-attrs", str(first), str(second)], stdout=subprocess.PIPE,
                                   stderr=errors, stdin=subprocess.DEVNULL, text=True, errors="replace")

        def stop():
            late.set()
            process.kill()
        timer = threading.Timer(300, stop)
        timer.start()
        for line in process.stdout:
            if line.strip() and not FILE_NUMBERS.search(line.rstrip()) and not is_known(line):
                count += 1
                if count <= 1000:
                    lines.append(line)
            printed += len(line)
            if printed > MOST_OUTPUT:  # One missing time step can print millions of lines.
                process.kill()
                break
        process.stdout.close()
        status = process.wait()
        timer.cancel()
        errors.seek(0)
        complaint = errors.read(10000)
    result = {"differences": count, "seconds": round(time.perf_counter() - start, 2), "all": printed <= MOST_OUTPUT}
    if late.is_set():
        complaint, status = "not finished after 300 s", 2
    if status in (0, 1) or not result["all"]:
        result |= {"verdict": "differ" if count or not result["all"] else "same", "first": lines[0].strip()[:300] if lines else ""}
    else:
        reasons = complaint.strip().splitlines() or [f"stopped with {status}"]
        result |= {"verdict": "error", "first": reasons[0][:300]}
    return result, "".join(lines) + complaint


# ---------------------------------------------------------------- building models

class Bench:
    state = False  # Build models that can write their whole state, for compare_state.py

    def __init__(self, options):
        self.options = options
        self.root = options.root
        self.src = options.root / "src"
        self.work = options.root / "work"
        self.env = dict(os.environ, DOTNET_ROOT=str(options.dotnet.parent), DOTNET_CLI_TELEMETRY_OPTOUT="1",
                        CCACHE_DISABLE="1", VELOSIM_CACHE_SIZE="0")  # Build times are times of real builds.
        self.env["PATH"] = f"{options.dotnet.parent}:{self.env['PATH']}"
        self.commits = {}
        self.notes = json.loads(os.environ.get("SPEED_BENCH_NOTES", "[]"))  # From before the change of script

    # -- sources and tools

    def git(self, *args, cwd=None, limit=300) -> str:
        done = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, timeout=limit,
                              env=dict(self.env, GIT_TERMINAL_PROMPT="0"))
        if done.returncode:
            raise Failure(f"git {args[0]}: {done.stderr.strip()[-300:]}")
        return done.stdout.strip()

    def fetch(self):
        """Bring every source to its newest main, or to its fixed commit. Without a network, use what is here."""
        self.src.mkdir(parents=True, exist_ok=True)
        for name, (address, commit) in SOURCES.items():
            tree = self.src / name
            for attempt in range(4):
                try:
                    if not (tree / ".git").exists():
                        shutil.rmtree(tree, ignore_errors=True)
                        self.git("clone", "-q", address, str(tree), limit=600)
                    elif commit is None:
                        self.git("fetch", "-q", "origin", "main", cwd=tree, limit=90)
                    self.git("checkout", "-q", "--detach", "--force", commit or "origin/main", cwd=tree)
                    break
                except (Failure, subprocess.TimeoutExpired) as error:
                    last = str(error)
                    time.sleep(20 * attempt)
            else:
                if not (tree / ".git").exists():
                    raise SystemExit(f"Can't get {name}: {last}")
                self.notes.append(f"{name} could not be fetched, so its last copy was used ({last[:160]}).")

    def fetch_open(self) -> set:
        """Bring the repositories of the open designs to their fixed commits. Returns those that are missing.

        They get ten minutes in all, so that a slow network doesn't take the time of the other designs.
        """
        end = time.time() + 600
        missing = set()
        for name, place in OPEN["repositories"].items():
            address, commit = place.split()
            tree = self.src / name
            try:
                if (tree / ".git").exists() and (self.options.no_fetch or self.git("rev-parse", "HEAD", cwd=tree) == commit):
                    continue
                if self.options.no_fetch:
                    raise Failure("no fetching")
                shutil.rmtree(tree, ignore_errors=True)
                self.git("clone", "-q", "--filter=blob:none", "--no-checkout", address, str(tree), limit=max(end - time.time(), 1))
                self.git("checkout", "-q", "--detach", commit, cwd=tree, limit=max(end - time.time(), 1))
            except (Failure, subprocess.TimeoutExpired) as error:
                self.notes.append(f"{name} could not be fetched, so the designs that need it were left out ({str(error)[:160]}).")
                shutil.rmtree(tree, ignore_errors=True)
                missing.add(name)
        return missing

    def use_newest_script(self):
        """Once this script is on main, the copy there runs, so fixes to it arrive by themselves."""
        newest = self.src / "VeloSim/tools/SpeedBench/speed.py"
        if newest.is_file() and newest.resolve() != Path(__file__).resolve() and "--fetched" not in sys.argv:
            print("Continuing with the script from main", flush=True)
            os.environ["SPEED_BENCH_NOTES"] = json.dumps(self.notes)
            os.execv(sys.executable, [sys.executable, "-B", str(newest), *sys.argv[1:], "--fetched"])

    def build_tools(self):
        for name in [*SOURCES, *(n for n in OPEN["repositories"] if (self.src / n / ".git").exists())]:
            self.commits[name] = self.git("rev-parse", "--short=10", "HEAD", cwd=self.src / name)
        version = subprocess.run([self.options.verilator, "--version"], capture_output=True, text=True).stdout
        if f"Verilator {VERILATOR_VERSION} " not in version:
            raise SystemExit(f"Need Verilator {VERILATOR_VERSION}, but {self.options.verilator} says: {version.strip()}")
        logs = self.work / "tools"
        # A finished build is copied here with its runtime headers. The next night can use it if its own build fails.
        ready = self.root / "build/ready"
        self.cli = ready / "cli"
        self.reader = ready / "velosim_csharp_uhdm"
        self.runtime = ready / "runtime"
        self.builder = ready / "velosim_build"
        build = self.root / "build/reader"
        cli = self.root / "build/cli"

        def frontend():
            shutil.rmtree(cli, ignore_errors=True)
            # A native program. Compiling it takes a minute, but took 15 on a PC that was busy with other work.
            command([self.options.dotnet, "publish", "src/Vfe.Cli", "-c", "Release", "-o", cli],
                    self.src / "velosim-frontend/csharp", logs / "frontend.log", 2400, self.env, "front end build")

        def reader():
            # -O1 builds the code generator several times faster than -O3 and doesn't change the models it writes.
            command(["cmake", "-G", "Ninja", "-S", self.src / "VeloSim", "-B", build, "-DCMAKE_BUILD_TYPE=Release",
                     f"-DCMAKE_CXX_COMPILER={CXX}", "-DCMAKE_C_COMPILER=clang-19", "-DVELOSIM_BUILD_COMPILER=ON",
                     "-DVFE_ENABLE_NATIVE_SIMD=OFF", "-DCMAKE_CXX_FLAGS=-march=x86-64-v3",
                     "-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG",
                     f"-DVELOSIM_VFE_CPP_DIR={self.src / 'velosim-frontend/cpp'}"],
                    self.root, logs / "configure.log", 300, self.env, "configure")
            command(["ninja", "-C", build, "velosim_csharp_uhdm"], self.root, logs / "reader.log", 3600, self.env,
                    "VeloSim build")

        try:
            with concurrent.futures.ThreadPoolExecutor(2) as pool:
                for job in [pool.submit(frontend), pool.submit(reader)]:
                    job.result()
            fresh = self.root / "build/fresh"
            shutil.rmtree(fresh, ignore_errors=True)
            shutil.copytree(cli, fresh / "cli")
            for tool in ("velosim_csharp_uhdm", "velosim_build"):
                shutil.copy(build / "bin" / tool, fresh)
            shutil.copytree(self.src / "VeloSim/native/compiler", fresh / "runtime")
            shutil.copy(self.src / "VeloSim/tools/M10Qualification/upstream_host.cpp", fresh / "runtime")
            (fresh / "commits.json").write_text(json.dumps(self.commits))
            shutil.rmtree(ready, ignore_errors=True)
            fresh.rename(ready)
        except Failure as failure:
            if not (ready / "commits.json").is_file():
                raise SystemExit(f"VeloSim can't be built, and there is no earlier build: {failure}") from None
            wanted = self.commits
            self.commits = {**wanted, **{k: v for k, v in json.loads((ready / "commits.json").read_text()).items()
                                         if k in ("VeloSim", "velosim-frontend", "RailwayForge")}}
            self.notes.append(f"**Tonight's VeloSim could not be built, so an older build was timed.** Wanted: VeloSim "
                              f"{wanted['VeloSim']}, front end {wanted['velosim-frontend']}. Reason: {failure}")
        self.sampler = self.root / "build/sampler.so"
        command([CXX, "-std=c++20", "-O2", "-shared", "-fPIC", HERE / "sampler.cpp", "-o", self.sampler], self.root,
                logs / "sampler.log", 120, self.env, "sampler build")

    # -- one model

    def utilities(self) -> Path:
        original = self.src / "rtlmeter/rtl/__rtlmeter_utils.sv"
        if not self.state:
            return original
        # For compare_state.py: "+state" with "+max_cycles" writes one time step to the waveform, the last one.
        # "+trace" has to be there as well, because RTLMeter's main program looks for it.
        text, stop, start = original.read_text(), "    if (cycles >= max_cycles) begin\n", 'if ($test$plusargs("trace")) begin'
        if stop not in text or start not in text:
            raise Failure("elaborate: RTLMeter's helper module has changed")
        changed = self.work / "state_utils.sv"
        self.work.mkdir(parents=True, exist_ok=True)
        dump = """`ifdef __RTLMETER_TRACE_VCD
      if ($test$plusargs("state")) begin
        $dumpfile("trace.vcd");
        $dumpvars;
      end
`endif
"""
        changed.write_text(text.replace(stop, stop + dump).replace(start, 'if ($test$plusargs("trace") && !$test$plusargs("state")) begin'))
        return changed

    def includes(self, design: Design, out: Path) -> Path:
        folder = out / "include"
        folder.mkdir(parents=True, exist_ok=True)
        for f in design.includes:
            shutil.copytree(f, folder / f.name, dirs_exist_ok=True) if f.is_dir() else shutil.copy(f, folder)
        shutil.copy(self.src / "rtlmeter/rtl/__rtlmeter_top_include.vh", folder)
        return folder

    def velosim(self, design: Design, trace: bool) -> tuple:
        """Build a VeloSim model. Returns the program and the seconds each step took."""
        out = self.work / design.name / ("velosim-trace" if trace else "velosim")
        shutil.rmtree(out, ignore_errors=True)
        out.mkdir(parents=True)
        defines = {"__RTLMETER_MAIN_CLOCK": design.clock, **design.velosim_defines, **design.defines}
        if trace:
            defines["__RTLMETER_TRACE_VCD"] = 1
        graph = out / "design.uhdm"
        elaborate = [self.cli / "vfe-cs", "--no-skip-identical", "--single-unit", "--uhdm", graph, "--top-module",
                     design.top, "-I", self.includes(design, out)]
        generate = [self.reader, graph, out / "Vt.h", "--settle-reads", "--self-driven", "--stats", out / "stats.txt"]
        options = iter(design.options)
        for option in options:
            if option.startswith("-G"):
                elaborate += ["-G", option[2:]]
            elif option == "--timescale":
                scale = next(options)
                elaborate += [option, scale]  # Time literals become numbers there.
                generate += [option, scale]
            elif option in ("--unroll-count", "--unroll-stmts"):  # These only tune Verilator.
                next(options)
            elif option in ("--autoflush", "--no-assert-case"):
                generate.append(option)
            elif not option.startswith("-Wno-"):
                raise Failure(f"elaborate: no VeloSim option for {option}")
        for name, value in defines.items():
            elaborate += ["-D", f"{name}={value}"]
        if trace:
            generate.append("--trace")
        elif self.state:
            generate.append("--save-state")
        if design.cpp:
            generate += ["--dpi-hdr", out / "Vsim__Dpi.h"]
        times = {}

        def step(what, args):
            start = time.time()
            command(args, out, out / f"{what}.log", LIMITS[what], self.env, what)
            times[what] = round(time.time() - start, 1)
        step("elaborate", [*elaborate, self.utilities(), *design.sources])
        step("generate", generate)
        # Only two-state models can be compared with Verilator.
        with open(out / "Vt.h", encoding="utf-8", errors="replace") as model:
            if any(FOUR_STATE_MARK.search(line) for line in model):
                raise Failure("generate: the model is four-state, so it was not timed")
        extra = []
        if design.cpp:
            (out / "verilated.h").write_text('#pragma once\n#include "velosim_verilated.hpp"\n')
            for f in design.cpp_includes:
                shutil.copy(f, out)
            extra = ["-DVERILATOR", *design.cpp]
        level = ["-O1"] if trace else [*CXX_OPTIONS, LINE_NUMBERS]
        if self.state:
            level.append('-DVS_STATE_FILE="state.vcd"')
        # Several files at once, as Verilator's makefile does. VELOSIM_SINGLE_FILE=1 keeps the model in one.
        divided = [self.builder, "--model", out / "Vt.h", "-j", self.options.jobs, "--"] if self.builder.is_file() else []
        step("compile", [*divided, CXX, "-std=c++26", *level, "-pthread", f"-I{out}", f"-I{self.runtime}", "-DVS_TIMING_LOOP=1",
                         "-DVS_SELF_DRIVEN=1", "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL", f"-DVS_TRACE={int(trace)}", '-DVS_TRACE_FILE="trace.vcd"',
                         self.runtime / "upstream_host.cpp", *extra, "-o", out / "model"])
        return out / "model", times

    def verilator(self, design: Design, trace: bool, plain: bool = False) -> tuple:
        """Build a Verilator model, or reuse the one from an earlier night if nothing in it changed.

        `plain` leaves out Verilator's own optimizations (-O0).
        """
        if plain:
            design = dataclasses.replace(design, options=[*design.options, "-O0"])
        key = hashlib.sha256()
        includes = [f for i in design.includes for f in (sorted(i.rglob("*.*")) if i.is_dir() else [i])]
        for f in [*design.sources, *includes, *design.cpp, *design.cpp_includes, self.utilities()]:
            key.update(Path(f).read_bytes())
        threads = str(self.options.threads)
        key.update(json.dumps([VERILATOR_VERSION, CXX, CXX_OPTIONS, design.top, design.clock, design.defines,
                               design.options, trace, threads, *(["state"] if self.state else [])], sort_keys=True, default=str).encode())
        kind = "state" if self.state else "plain" if plain else str(trace)
        out = self.root / "verilator-models" / f"{design.name}-{key.hexdigest()[:16]}"
        exe = out / "obj/Vsim"
        if (out / "times.json").is_file() and exe.is_file():
            return exe, json.loads((out / "times.json").read_text())
        for old in out.parent.glob(f"{design.name}-*"):  # Models of older sources or options
            if (old / "kind").is_file() and (old / "kind").read_text() == kind:
                shutil.rmtree(old)
        shutil.rmtree(out, ignore_errors=True)
        out.mkdir(parents=True)
        (out / "kind").write_text(kind)
        defines = {"__RTLMETER_MAIN_CLOCK": design.clock, **design.defines}
        if trace:
            defines["__RTLMETER_TRACE_VCD"] = 1
        args = [self.options.verilator, "--cc", "--exe", "--timing", "-Wno-fatal", "--prefix", "Vsim", "--Mdir", "obj",
                "--top-module", design.top, f"+incdir+{self.includes(design, out)}", "--threads", threads,
                "-CFLAGS", f"-D__RTLMETER_THREADS={threads}",
                *(o for o in design.options if o != "-Wno-USEBEFOREDECL")]  # 5.050 doesn't know that warning yet.
        if trace:
            args.append("--trace-vcd")
        if self.state:
            args += ["--trace-max-array", str(MOST_ELEMENTS), "--trace-max-width", "0"]
        args += [f"+define+{name}={value}" for name, value in defines.items()]
        if design.cpp_includes:
            for f in design.cpp_includes:
                shutil.copy(f, out)
            args += ["-CFLAGS", f"-I{out}"]
        (out / "files").write_text("\n".join(map(str, [
            self.utilities(), *design.sources, *design.cpp, self.src / "rtlmeter/rtl/__rtlmeter_main.cpp"])) + "\n")
        times = {}
        start = time.time()
        command([*args, "-f", "files"], out, out / "verilate.log", LIMITS["verilate"], self.env, "verilate")
        times["verilate"] = round(time.time() - start, 1)
        start = time.time()
        level = "-O1" if trace else " ".join(CXX_OPTIONS)
        # Verilator's "slow" files hold set-up code that runs once, so they keep its default, no optimization.
        command(["make", f"-j{self.options.jobs}", "-C", "obj", "-f", "Vsim.mk", f"CXX={CXX}", f"LINK={CXX}",
                 f"OPT_FAST={level}", f"OPT_GLOBAL={level}"], out, out / "compile.log", LIMITS["compile"], self.env, "compile")
        times["compile"] = round(time.time() - start, 1)
        (out / "times.json").write_text(json.dumps(times))
        return exe, times

    # -- checks and timing

    def check(self, design: Design, models: dict) -> dict:
        """Run the short program to its end on both simulators and compare text and cycle count."""
        runs = {}
        for name, exe in models.items():
            folder = self.work / design.name / f"check-{name}"
            runs[name] = simulate(exe, folder, design.check_files, design.check_args, LIMITS["check"])
            if design.check_script:
                done = subprocess.run([str(design.check_script)], cwd=folder, capture_output=True, text=True, timeout=60)
                if done.returncode:
                    raise Failure(f"check: {name} did not end its short program correctly")
        a, b = runs["velosim"], runs["verilator"]

        def text(run):  # $finish messages and Verilator's own report differ by design.
            # Initial blocks may start in any order, so the order of lines can differ too. compare_state.py lists that.
            return sorted(l for l in run.output.splitlines() if l.strip() and not re.match(r"- |RTLMeter:", l))
        if a.cycles != b.cycles:
            raise Failure(f"check: {a.cycles} cycles, Verilator {b.cycles}")
        if text(a) != text(b):
            pair = next(((x, y) for x, y in zip(text(a), text(b)) if x != y), ("missing or extra lines", ""))
            raise Failure(f"check: output differs: {pair[0][:100]!r}, Verilator {pair[1][:100]!r}")
        return {"cycles": a.cycles}

    def trace(self, design: Design, name: str, build) -> Path:
        """Build a model that writes waveforms, run its short program and return the waveform."""
        exe, _ = build(design, True)
        folder = self.work / design.name / f"waves-{name}"
        simulate(exe, folder, design.check_files, [*design.check_args, "+trace", f"+max_cycles={design.wave_cycles}"],
                 LIMITS["check"])
        if not (folder / "trace.vcd").is_file():
            raise Failure(f"waves: {name} wrote no waveform")
        return folder / "trace.vcd"

    def waves(self, design: Design) -> dict:
        """Compare the waveforms of both simulators, apart from the timed runs.

        Where the standard leaves the order open, Verilator's answer can depend on its own optimizations, mostly at time 0.
        So if the waveforms differ, those of a Verilator model without them count, and only what differs there is reported.
        """
        ours = self.trace(design, "velosim", self.velosim)
        result = self.compare_waves(design, ours, self.trace(design, "verilator", self.verilator))
        if result["equal"] or not result["agree"]:
            return result
        try:
            plain = self.compare_waves(design, ours, self.trace(
                design, "verilator-plain", lambda d, trace: self.verilator(d, trace, plain=True)))
        except (Failure, OSError, subprocess.SubprocessError) as error:
            result["first"] += f" (not compared with Verilator -O0: {str(error)[:120]})"
            return result
        return plain | {"optimized": {key: result[key] for key in ("first", "tools")}}

    def compare_waves(self, design: Design, ours: Path, theirs: Path) -> dict:
        traces = {"velosim": ours, "verilator": theirs}
        shared, only = share_signals(ours, theirs)
        if not shared:
            raise Failure("waves: the two waveforms have no signal in common")
        tools, texts = {}, {}
        for name, tool in self.options.wavediffs.items():
            tools[name], texts[name] = judge(tool, ours, theirs, known_differences(design.name))
            (self.work / design.name / f"wavediff-{name}.txt").write_text(texts[name])
            if name == "WaveForge":  # Values that a file writes twice at the same time. Files without any aren't named.
                found = {file: int(count) for file, count in DUPLICATES.findall(texts[name])}
                tools[name]["duplicates"] = {side: found.get(str(file), 0) for side, file in traces.items()}
        verdicts = {t["verdict"] for t in tools.values()}
        agree = len(verdicts) == 1
        speaks = next((t for t in tools.values() if t["verdict"] != "same"), None)
        result = {"equal": verdicts == {"same"}, "agree": agree, "tools": tools, "first": speaks["first"] if speaks else "",
                  "cycles": design.wave_cycles, "signals": shared, "only_velosim": only[0], "only_verilator": only[1],
                  "bytes": sum(f.stat().st_size for f in traces.values())}
        if not agree:
            result["kept"] = str(self.keep(design, traces, texts))
        return result

    def keep(self, design: Design, traces: dict, texts: dict) -> Path:
        """Keep two waveforms that the tools disagree about. Only the newest nights stay."""
        nights = self.root / "disagreements"
        folder = nights / datetime.date.today().isoformat() / design.name
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        for name, file in traces.items():
            with open(file, "rb") as plain, gzip.open(folder / f"{name}.vcd.gz", "wb", compresslevel=1) as small:
                shutil.copyfileobj(plain, small)
        for name, text in texts.items():
            (folder / f"wavediff-{name}.txt").write_text(text)
        for old in sorted(f for f in nights.iterdir() if re.fullmatch(r"\d{4}-\d\d-\d\d", f.name))[:-KEPT_NIGHTS]:
            shutil.rmtree(old)
        return folder

    def hot_spots(self, design: Design, exe: Path, cycles: int) -> dict:
        """Where VeloSim's model spends its time: the share of each function, and the busiest lines of the model."""
        folder = self.work / design.name / "profile"
        file = self.work / design.name / "samples.txt"
        file.unlink(missing_ok=True)
        simulate(exe, folder, design.long_files, [*design.long_args, f"+max_cycles={cycles}"],
                 self.options.seconds * 20 + 60, dict(os.environ, LD_PRELOAD=str(self.sampler), SPEED_BENCH_SAMPLES=str(file)))
        samples = collections.Counter(file.read_text().split())
        places = [a for a in samples if a.startswith("0x")]
        found = subprocess.run(["addr2line", "-aiCfe", str(exe)], input="\n".join(places), capture_output=True, text=True,
                               timeout=300).stdout
        source = (exe.parent / "Vt.h").read_text(errors="replace").splitlines()
        functions, lines = collections.Counter(), collections.Counter()
        # Each address is followed by the function and place of every inlined call, innermost first.
        for address, calls in zip(places, re.split(r"^0x[0-9a-f]+\n", found, flags=re.MULTILINE)[1:]):
            calls = calls.splitlines()
            functions[re.sub(r"^Vt::|\(.*", "", calls[0])] += samples[address]
            # The statement of the model that the time went to, not the line of the helper that it calls.
            for place in reversed(calls[1::2]):
                path, _, number = place.split(" ")[0].rpartition(":")
                if path.endswith("/Vt.h") and number.isdigit() and int(number) > 0:
                    lines[f"{number}: {source[int(number) - 1].strip()[:240]}"] += samples[address]
                    break
        for name, number in samples.items():
            if not name.startswith("0x"):
                functions[f"{name} (library)"] += number
        total = max(sum(samples.values()), 1)

        def share(counter, most):
            return {name: round(100 * number / total, 1) for name, number in counter.most_common(most)}
        return {"samples": total, "functions": share(functions, 10), "lines": share(lines, 10)}

    def time_models(self, design: Design, models: dict, between=lambda: None) -> dict:
        """Median speed of each model. They take turns, so a change in the machine's load hits all of them.

        Between two turns, when no model runs, it calls `between`.
        """
        target = self.options.seconds
        state = {}
        for name, exe in models.items():
            folder = self.work / design.name / f"run-{name}"

            def run(cycles, exe=exe, folder=folder):
                return simulate(exe, folder, design.long_files, [*design.long_args, f"+max_cycles={cycles}"], target * 20 + 60)
            start = min(run(1).cpu for _ in range(3))
            # Lengthen the run until it takes the wanted time or the program ends.
            cycles = design.long_cycles or 1000
            while True:
                probe = run(cycles)
                spent = probe.cpu - start
                if design.long_cycles or probe.cycles < cycles or spent >= target * 0.6:
                    break
                cycles = int(cycles * min(max(1.1 * target / max(spent, 0.001), 1.5), 50))
            state[name] = {"run": run, "start": start, "cycles": cycles, "rates": [], "spent": [], "walls": [],
                           "ended": probe.cycles < cycles}
        for turn in range(self.options.runs):
            if turn:
                between()
            for s in state.values():
                r = s["run"](s["cycles"])
                time_ = r.wall if self.options.threads > 1 else r.cpu
                s["rates"].append(r.cycles / max(time_ - s["start"], 1e-6))
                s["spent"].append(time_ - s["start"])
                s["simulated"] = r.cycles
        return {name: {"rate": statistics.median(s["rates"]), "slowest": min(s["rates"]), "fastest": max(s["rates"]),
                       "cycles": s["simulated"], "seconds": round(statistics.median(s["spent"]), 3),
                       "start": round(s["start"], 3), "too_short": statistics.median(s["spent"]) < 1.0}
                for name, s in state.items()}


# ---------------------------------------------------------------- results

class Results:
    """The results folder. With --push it is a clone of the results branch, and nothing else is ever pushed."""

    def __init__(self, bench: Bench):
        self.bench = bench
        self.folder = bench.root / "results"
        self.nights = self.folder / "nights"

    def open(self):
        if self.bench.options.push and not (self.folder / ".git").exists():
            self.folder.mkdir(parents=True, exist_ok=True)
            self.bench.git("init", "-q", "-b", RESULTS_BRANCH, cwd=self.folder)
            self.bench.git("remote", "add", "origin", RESULTS_REPOSITORY, cwd=self.folder)
        if self.bench.options.push:
            self.synchronize()
        self.nights.mkdir(parents=True, exist_ok=True)

    def synchronize(self):
        """Take in what other runs added to the results branch, such as notes from the optimization pass."""
        git = self.bench.git
        try:
            if not git("ls-remote", "origin", f"refs/heads/{RESULTS_BRANCH}", cwd=self.folder, limit=60):
                return
            git("fetch", "-q", "origin", RESULTS_BRANCH, cwd=self.folder, limit=120)
            try:
                git("rev-parse", "--verify", "-q", "HEAD", cwd=self.folder)
            except Failure:
                git("checkout", "-q", "-B", RESULTS_BRANCH, "FETCH_HEAD", cwd=self.folder)
                return
            git(*self.identity(), "rebase", "-q", "FETCH_HEAD", cwd=self.folder)
        except (Failure, subprocess.TimeoutExpired) as error:
            self.bench.notes.append(f"The results branch could not be read ({str(error)[:160]}).")

    @staticmethod
    def identity():
        return ["-c", "user.name=VeloSim speed run", "-c", "user.email=speed-run@localhost"]

    def before(self, date: str) -> list:
        """Earlier nights on this machine, newest first."""
        found = []
        for f in sorted(self.nights.glob("*.json"), reverse=True):
            night = json.loads(f.read_text())
            if night["date"] < date and night["machine"]["name"] == platform.node():
                found.append(night)
        return found

    def merges(self, repository: str, old: str, new: str) -> list:
        """What was merged between two commits: commit and title."""
        try:
            log = self.bench.git("log", "--first-parent", "--merges", "--format=%h %s: %b%x00", f"{old}..{new}",
                                 cwd=self.bench.src / repository, limit=30)
        except (Failure, subprocess.TimeoutExpired):
            return [f"{old}..{new}, which could not be read"]
        titles = [entry.strip().split("\n")[0] for entry in log.split("\0") if entry.strip()]
        return [re.sub(r"Merge pull request (#\d+) from [^:]*", r"\1", title)[:150] for title in titles]

    def save(self, night: dict, earlier: list):
        (self.nights / f"{night['date']}.json").write_text(json.dumps(night, indent=1) + "\n")
        (self.folder / "latest.md").write_text(report(night, earlier))
        try:
            text = attention.write([*reversed(earlier), night], self.merges)
        except Exception as error:  # The list must never cost the night its results.
            text = f"# To look at after the speed run {night['date']}\n\nThis list could not be made: {error!r}\n"
        (self.folder / "attention.md").write_text(text)
        if not self.bench.options.push:
            return
        git = self.bench.git
        try:
            git("add", "nights", "latest.md", "attention.md", cwd=self.folder)
            if git("status", "--porcelain", "--untracked-files=no", cwd=self.folder):
                git(*self.identity(), "commit", "-q", "-m", f"Speed run {night['date']}", cwd=self.folder)
            self.synchronize()
            git("-c", "credential.helper=", "-c", "credential.helper=!gh auth git-credential", "push", "-q", "origin",
                f"HEAD:refs/heads/{RESULTS_BRANCH}", cwd=self.folder, limit=120)
        except (Failure, subprocess.TimeoutExpired) as error:
            print(f"The results stay on this machine, because pushing failed: {error}", flush=True)


def speed(value: float) -> str:
    return f"{value / 1e6:.2f}M" if value >= 1e6 else f"{value / 1e3:.1f}K" if value >= 1e3 else f"{value:.0f}"


def report(night: dict, earlier: list) -> str:
    rows, failures, shaky, behind, slower, circles = [], [], [], [], [], []
    for name, d in night["designs"].items():
        old = next((n["designs"][name] for n in earlier if n["designs"].get(name, {}).get("speed")), None)
        if d.get("loop_problem"):
            circles.append(f"- **{name}**: {d['loop_problem']}")
        if d.get("failure"):
            failures.append(f"- **{name}**: {d['failure']}")
        if not d.get("speed"):
            continue
        ours, theirs = d["speed"]["velosim"], d["speed"]["verilator"]
        ratio = ours["rate"] / theirs["rate"]
        against = f"{ratio:.2f}x faster" if ratio >= 1 else f"{1 / ratio:.1f}x slower"
        if ratio < 1 and (hot := d.get("hot")):
            behind.append((ratio, [
                f"- **{name}**, {ratio:.2f} of Verilator's speed. Functions: "
                + ", ".join(f"`{f}` {share:.0f}%" for f, share in list(hot["functions"].items())[:3]),
                *(f"  - {share:.1f}%, line `{line}`" for line, share in list(hot["lines"].items())[:6])]))
        if old:
            before = old["speed"]["velosim"]["rate"] / old["speed"]["verilator"]["rate"]
            if ratio < SLOWER * before:
                slower.append((ratio / before, f"- **{name}**: {ratio:.2f} of Verilator's speed, {before:.2f} the last time"))
        change = f"{(ours['rate'] / old['speed']['velosim']['rate'] - 1) * 100:+.0f}%" if old else "first time"
        waves = d.get("waves")
        skips = d.get("skipping")
        idle = "not known" if not skips else "skipped" if skips["on"] else f"recalculated: {skips['reason']}"
        look = ("not compared" if waves is None else
                "same as Verilator -O0" if waves.get("equal") and waves.get("optimized") else "same" if waves.get("equal") else
                "the tools disagree" if not waves.get("agree", True) else "differ")
        doubts = disturbances(d)
        if doubts:
            against += " (uncertain)"
            shaky.append(f"- {name}: " + ", ".join(doubts))
        rows.append((ratio, f"| {name} | {d['program']} | {speed(theirs['rate'])} | {speed(ours['rate'])} | {against} | {change} | {idle} | {look} |"))
    hot = []
    for name, d in night["designs"].items():
        if not d.get("hot"):
            continue
        old = next((n["designs"][name]["hot"]["functions"] for n in earlier if n["designs"].get(name, {}).get("hot")), None)
        parts = [f"`{f}` {share:.0f}%" + (f" (was {old.get(f, 0):.0f}%)" if old else "")
                 for f, share in list(d["hot"]["functions"].items())[:5]]
        hot += [f"- **{name}**: " + ", ".join(parts),
                *(f"  - {share:.1f}%, line `{line[:110]}`" for line, share in list(d["hot"]["lines"].items())[:3])]
    tools = []
    for name, d in night["designs"].items():
        if found := (d.get("waves") or {}).get("tools"):
            size = d["waves"]["bytes"] / 1e6
            tools.append(f"- {name} ({size:.1f} MB): " + ", ".join(
                f"{tool} {t['verdict']} in {t['seconds']:.2f} s" for tool, t in found.items()))
            if twice := found.get("WaveForge", {}).get("duplicates"):
                tools[-1] += f". Values written twice at one time: VeloSim {twice['velosim']}, Verilator {twice['verilator']}"
    machine = night["machine"]
    text = [f"# Speed run {night['date']}", "",
            *(["**Nothing was measured: every design failed. The reasons are below.**", ""]
              if night["finished"] and not rows else []),
            f"VeloSim `{night['commits']['VeloSim']}`, front end `{night['commits']['velosim-frontend']}`, Verilator "
            f"{night['verilator']}. {machine['name']}, {machine['cpu']}, load {machine['load']} at the start.",
            f"Two-state models, {night['threads']} thread(s), {night['compiler']} with `{night['options']}`. Simulated "
            "cycles per second without start-up, median of "
            f"{night['runs']} runs. Slowest first.", "",
            "| Design | Program | Verilator | VeloSim | VeloSim is | Since the last night | Unchanged logic | Waveforms |",
            "|---|---|---|---|---|---|---|---|", *[row for _, row in sorted(rows)], ""]
    for title, lines in (("New or larger settle loops", circles), ("Slower than the last time", [line for _, line in sorted(slower)]),
                         ("Where VeloSim is behind, worst first", [line for _, part in sorted(behind) for line in part]),
                         ("Notes", [f"- {n}" for n in night["notes"]]), ("Failures", failures),
                         ("Waveform tools", tools), ("VeloSim's hot spots", hot), ("Uncertain timings", shaky),
                         ("Not run tonight", [f"- {n}" for n in night["not_run"]])):
        if lines:
            text += [f"## {title}", "", *lines, ""]
    if not night["finished"]:
        text.append("The run was still going when this was written.\n")
    return "\n".join(text)


# ---------------------------------------------------------------- the night

def machine() -> dict:
    cpu = next((l.split(":", 1)[1].strip() for l in Path("/proc/cpuinfo").read_text().splitlines()
                if l.startswith("model name")), "unknown processor")
    return {"name": platform.node(), "cpu": cpu, "cores": os.cpu_count(), "load": round(os.getloadavg()[0], 2)}


def stop_time(text: str) -> float:
    """The next time the clock shows HH:MM."""
    now = datetime.datetime.now()
    hour, minute = map(int, text.split(":"))
    end = now.replace(hour=hour, minute=minute, second=0, microsecond=0)
    return (end if end > now else end + datetime.timedelta(days=1)).timestamp()


def order(designs: list, earlier: list) -> list:
    """The core set first, then the others of every night, then the rest, those not run for the longest time first."""
    def last_run(design):
        return next((n["date"] for n in earlier if design.name in n["designs"]), "")
    return ([d for d in designs if d.core] + [d for d in designs if d.nightly]
            + sorted((d for d in designs if not d.core and not d.nightly), key=last_run))


def waves_can_wait(design: Design, earlier: list) -> bool:
    """Whether a giant's waveforms were compared so lately that other designs go first."""
    return design.name in GIANTS and any(n["designs"].get(design.name, {}).get("waves") for n in earlier[:WAVES_EVERY - 1])


def skipping(model: str) -> dict:
    """Whether a generated model skips logic whose inputs didn't change. Older models don't say."""
    note = SKIP_NOTE.search(model)
    return {} if note is None else {"on": bool(note[1]), "reason": note[2] or ""}


def one_design(bench: Bench, design: Design, built) -> dict:
    result = {"program": design.program, "started": datetime.datetime.now().strftime("%H:%M")}
    try:
        models = {}
        result["build"] = {}
        for name in ("velosim", "verilator"):
            models[name], result["build"][name] = built[name].result()
        result["skipping"] = skipping((models["velosim"].parent / "Vt.h").read_text(errors="replace"))
        report = (models["velosim"].parent / "stats.txt").read_text(errors="replace")
        result["loops"], _ = loops.read(report)
        if wrong := loops.problem(design.name, report, json.loads(loops.LIMITS.read_text())):
            result["loop_problem"] = wrong
        result["check"] = bench.check(design, models)
        load = Load()
        result["speed"] = bench.time_models(design, models, load.between)
        result["load"] = load.end()
        try:
            result["hot"] = bench.hot_spots(design, models["velosim"], result["speed"]["velosim"]["cycles"])
        except (Failure, OSError, subprocess.SubprocessError) as error:
            bench.notes.append(f"{design.name} has no hot spots: {str(error)[:200]}")
    except Failure as failure:
        result["failure"] = str(failure)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        result["failure"] = f"{type(error).__name__}: {error}"[:300]
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path.home() / "velosim-speed", help="folder for everything it makes")
    parser.add_argument("--verilator", type=Path, help="default: ROOT/verilator/bin/verilator")
    parser.add_argument("--dotnet", type=Path, default=Path.home() / ".dotnet/dotnet")
    parser.add_argument("--wavediff", type=Path, help="wavediff from wavetools. Default: ROOT/tools/wavediff")
    parser.add_argument("--waveforge", type=Path, help="WaveForge's wavediff. Default: ROOT/tools/waveforge/wavediff")
    parser.add_argument("--stop-at", metavar="HH:MM", help="be finished by this local time")
    parser.add_argument("--designs", help="only these, separated by commas")
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--seconds", type=float, default=4, help="length of one timed run")
    parser.add_argument("--threads", type=int, default=1, help="threads per model, the same for both simulators")
    parser.add_argument("--jobs", type=int, default=3, help="C++ compilers at a time per model")
    parser.add_argument("--no-fetch", action="store_true", help="use the sources in ROOT/src as they are")
    parser.add_argument("--no-waves", action="store_true")
    parser.add_argument("--push", action="store_true", help=f"save the results to the {RESULTS_BRANCH} branch")
    parser.add_argument("--fetched", action="store_true", help=argparse.SUPPRESS)
    options = parser.parse_args()
    options.root = options.root.resolve()
    options.verilator = options.verilator or options.root / "verilator/bin/verilator"
    options.wavediffs = {"wavetools": options.wavediff or options.root / "tools/wavediff",
                         "WaveForge": options.waveforge or options.root / "tools/waveforge/wavediff"}
    if options.threads > 1:
        raise SystemExit("VeloSim's models run on one thread, so a comparison with more threads wouldn't be fair")
    options.root.mkdir(parents=True, exist_ok=True)
    lock = open(options.root / "lock", "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise SystemExit("Another speed run is using this folder") from None
    if options.stop_at:
        deadline.end = stop_time(options.stop_at)

        def give_up():  # The last resort, if a step ignores the time that is left.
            print("Out of time", flush=True)
            with running_lock:
                for pid in running:
                    os.killpg(pid, signal.SIGKILL)
            os._exit(3)
        alarm = threading.Timer(deadline.left() + 60, give_up)
        alarm.daemon = True
        alarm.start()

    bench = Bench(options)
    if not options.no_fetch:
        if not options.fetched:
            bench.fetch()
        bench.use_newest_script()
    results = Results(bench)
    results.open()
    date = datetime.date.today().isoformat()
    earlier = results.before(date)
    missing = bench.fetch_open()
    designs = own_designs(bench.src) + open_designs(bench.src, missing) + [rtlmeter_design(bench.src, name) for name in RTLMETER]
    if options.designs:
        wanted = options.designs.split(",")
        if unknown := set(wanted) - {d.name for d in designs}:
            raise SystemExit(f"Unknown designs: {', '.join(sorted(unknown))}")
        designs = [d for d in designs if d.name in wanted]
    designs = order(designs, earlier)
    if not options.no_waves:
        for name, tool in list(options.wavediffs.items()):
            if not tool.is_file():
                bench.notes.append(f"{name}'s wavediff did not check the waveforms, because {tool} is missing.")
                del options.wavediffs[name]
        options.no_waves = not options.wavediffs
    bench.build_tools()

    night = {"date": date, "started": datetime.datetime.now().isoformat(timespec="seconds"), "finished": False,
             "machine": machine(), "commits": bench.commits, "verilator": VERILATOR_VERSION, "threads": options.threads,
             "compiler": CXX, "options": " ".join(CXX_OPTIONS), "runs": options.runs, "designs": {},
             "not_run": [], "notes": bench.notes}
    core = [d for d in designs if d.core]
    rest = [d for d in designs if not d.core]
    # Builds never overlap timed runs. The core set is built, timed and saved first, then the others one by one.
    for group in ([core] if core else []) + [[d] for d in rest]:
        if deadline.left() < 600 and group is not core:
            night["not_run"] += [d.name for d in group]
            continue
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            built = {d.name: {"velosim": pool.submit(bench.velosim, d, False),
                              "verilator": pool.submit(bench.verilator, d, False)} for d in group}
        for design in group:
            entry = one_design(bench, design, built[design.name])
            night["designs"][design.name] = entry
            summary = entry.get("failure") or " ".join(f"{n} {speed(s['rate'])}" for n, s in entry["speed"].items())
            print(f"{datetime.datetime.now():%H:%M:%S} {design.name}: {summary}", flush=True)
        results.save(night, earlier)
        if options.no_waves:
            continue
        for design in group:
            entry = night["designs"][design.name]
            building = sum(seconds for steps in entry.get("build", {}).values() for seconds in steps.values())
            if "check" not in entry or deadline.left() < 600 + building or waves_can_wait(design, earlier):
                continue
            try:
                entry["waves"] = bench.waves(design)
            except (Failure, OSError, subprocess.SubprocessError) as failure:
                entry["waves"] = {"equal": False, "first": str(failure)[:300]}
            if not entry["waves"]["equal"]:
                bench.notes.append(f"{design.name} waveforms: {entry['waves']['first']}")
            if "kept" in entry["waves"]:
                bench.notes.append(f"**The two wavediffs disagree about {design.name}.** Its waveforms are in {entry['waves']['kept']}")
            print(f"{datetime.datetime.now():%H:%M:%S} {design.name} waveforms: "
                  f"{'same' if entry['waves']['equal'] else entry['waves']['first']}", flush=True)
    night["finished"] = True
    night["ended"] = datetime.datetime.now().isoformat(timespec="seconds")
    results.save(night, earlier)
    print((results.folder / "latest.md").read_text())
    if not any(d.get("speed") for d in night["designs"].values()):
        raise SystemExit("Nothing was measured")


if __name__ == "__main__":
    main()
