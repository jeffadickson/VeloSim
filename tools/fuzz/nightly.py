#!/usr/bin/env python3
"""Runs all fuzz tests for a fixed time: libFuzzer on the runtime and on whole models, CsCheck and Hedgehog on the C# front end.

    nightly.py [--minutes 55] [--jobs 8] [--seed N] [--out fuzz-nightly] [--only NAME,...]

Set in the environment:
    VFE       the front end, .../vfe-cs or .../vfe-cs.dll
    READER    the generator, .../velosim_csharp_uhdm
    FRONTEND  the checkout of velosim-frontend, whose Vfe.FuzzTests are built (Release). By default next to this checkout
    CXX       clang++ with libFuzzer, by default clang++-19

Building the libFuzzer programs takes the first minutes of the time. Each run has its own seed, taken from the clock unless it is
given. Inputs that reach new code are kept in OUT/corpus, so that later runs start from them. Every failure is printed as

    FUZZ_FAILURE kind name        kind is WRONG, CRASH, HANG or TEST
    seed, shortened case, and the command that repeats it

and OUT/failures gets its input and full text. The last line is one of these, with exit code 0, 1 or 2:

    FUZZ_RESULT PASS ...          everything ran until the time was up, without a failure
    FUZZ_RESULT FAIL ...          at least one FUZZ_FAILURE
    FUZZ_RESULT INCOMPLETE ...    no failure, but something couldn't be built or run (each has a FUZZ_NOT_RUN line)
"""
import argparse, base64, collections, os, platform, re, shutil, signal, subprocess, sys, threading, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
RUNTIME, MODELS = ROOT / "native/compiler", ROOT / "tests/native"
CXX = os.environ.get("CXX", "clang++-19")
VFE, READER = os.environ.get("VFE", ""), os.environ.get("READER", "")
FRONTEND = Path(os.environ.get("FRONTEND", ROOT.parent / "velosim-frontend")).resolve()
DOTNET = os.environ.get("DOTNET", "dotnet")
MODEL_NAMES = ["array_index", "assoc_auto", "caller_field", "checked_index", "function_row", "indexed_pattern"]
FLAGS = ["-std=c++20", "-g", "-O1", "-w", "-pthread", "-fno-omit-frame-pointer", "-fsanitize=fuzzer,address,undefined",
         "-fno-sanitize-recover=undefined", *(["-march=x86-64-v3"] if platform.machine() in ("x86_64", "AMD64") else [])]
SLICE = 180   # at most this many seconds before the next libFuzzer program gets its turn

lock = threading.Lock()
lines, failures, not_run, inputs = [], [], [], collections.Counter()


def say(text):
    with lock:
        print(text, flush=True)
        lines.append(text)


def fail(kind, name, text):
    failures.append(name)
    say(f"FUZZ_FAILURE {kind} {name}\n{text.rstrip()}\n")


def missing(name, why):
    not_run.append(name)
    say(f"FUZZ_NOT_RUN {name}: {why.strip()[-1500:]}")


def sh(command, folder, seconds, **env):
    """The exit code, or None after a timeout, and the output. A timeout ends the whole process group."""
    p = subprocess.Popen([str(x) for x in command], cwd=folder, env=dict(os.environ, **env), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors="replace", start_new_session=True)
    try:
        out = p.communicate(timeout=max(1, seconds))[0]
        return p.returncode, out
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, signal.SIGKILL)
        return None, p.communicate()[0]


# ---- libFuzzer ----

def programs():
    """name: (source, defines, design, longest input)"""
    out = {f"runtime{d}": (HERE / "runtime_fuzz.cpp", [f"-DFUZZ_DOMAIN={d}"], None, 4096) for d in range(4)}
    out["wide"] = (HERE / "values_fuzz.cpp", ["-DFUZZ_DOMAIN=4"], HERE / "wide_model.sv", 700)
    out["fourstate"] = (HERE / "values_fuzz.cpp", ["-DFUZZ_DOMAIN=5"], HERE / "wide_model.sv", 700)
    out["text"] = (HERE / "text_fuzz.cpp", ["-DFUZZ_DOMAIN=6", "-fsanitize=float-cast-overflow", "-fno-sanitize-recover=float-cast-overflow"], None, 400)
    out |= {n: (MODELS / f"{n}_fuzz.cpp", [], MODELS / f"{n}_clock.sv", 128) for n in MODEL_NAMES}
    return out


def build(name, a, end):
    source, defines, design, _ = programs()[name]
    folder = a.out / "build" / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    if design:
        front = [DOTNET, VFE] if VFE.endswith(".dll") else [VFE]
        for command in ([*front, "--no-skip-identical", "--single-unit", "--uhdm", "s.uhdm", "--top-module", "t", design], [READER, "s.uhdm", "Vt.h", "--settle-reads"]):
            code, text = sh(command, folder, min(120, end - time.time()))
            if code: return f"exit code {code} of {' '.join(map(str, command))}\n{text}"
    code, text = sh([CXX, *FLAGS, *defines, "-I.", f"-I{RUNTIME}", source, "-o", "fuzz"], folder, min(600, end - time.time()))
    return None if code == 0 else "out of time" if code is None else text


def fuzz(name, a, seconds, seed):
    """One turn of a program. Returns False when it is not to run again."""
    folder, corpus, kept = a.out / "build" / name, a.out / "corpus" / name, a.out / "failures"
    corpus.mkdir(parents=True, exist_ok=True)
    options = [f"-max_len={programs()[name][3]}", "-timeout=60", "-rss_limit_mb=4096", "-print_final_stats=1"]
    code, text = sh(["./fuzz", corpus, f"-seed={seed}", f"-max_total_time={int(seconds)}", f"-artifact_prefix={folder}/", *options], folder, seconds + 90)
    if m := re.search(r"stat::number_of_executed_units: (\d+)", text): inputs[name] += int(m[1])
    if code == 0: return True
    found = re.search(r"Test unit written to (\S+)", text)
    if not found and code is None:
        fail("HANG", name, f"seed {seed}\nIt didn't stop after its {seconds:.0f} s.\n{text[-1500:]}")
        return False
    lead = re.search(r"^.*(FUZZ_WRONG_VALUE|runtime error:|ERROR: AddressSanitizer|ERROR: libFuzzer: (?!deadly signal)).*$", text, re.M)
    kind = "WRONG" if "FUZZ_WRONG_VALUE" in text else "HANG" if "libFuzzer: timeout" in text else "CRASH"
    case = kept / f"{name}-{seed}.input"
    if found:
        shutil.copy(found[1], case)
        # Shorter inputs may fail for another reason, so the first text is kept too.
        sh(["./fuzz", "-minimize_crash=1", "-max_total_time=60", f"-exact_artifact_path={case}.short", "-timeout=20", case], folder, 90)
        if Path(f"{case}.short").exists(): Path(f"{case}.short").replace(case)
    _, again = sh(["./fuzz", "-timeout=60", case], folder, 90) if found else (0, "")
    (kept / f"{name}-{seed}.txt").write_text(text + "\n---- shortened ----\n" + again)
    shorter = re.search(r"^.*(FUZZ_WRONG_VALUE|runtime error:|ERROR: AddressSanitizer).*$", again, re.M)
    frames = [f.strip() for f in re.findall(r"^\s+#\d+ .*$", again or text, re.M) if re.search(r"velosim|_fuzz\.cpp|Vt\.h", f)][:6]
    fail(kind, name, "\n".join(filter(None, [
        f"seed {seed}", lead and lead[0][:500], shorter and f"shortened: {shorter[0][:500]}", *frames,
        found and f"input (base64): {base64.b64encode(case.read_bytes()).decode()[:1000]}", found and f"repeat: {folder}/fuzz {case}"])))
    return False


def native(a, end, lanes, waiting, pending, seeds):
    """A worker: builds the programs, then runs them in turns until the time is up."""
    while time.time() < end - 10:
        with lock:
            share = (end - time.time()) * lanes / max(1, len(waiting))
            step = ("build", pending.popleft()) if pending else ("run", waiting.popleft()) if waiting else None
        if not step:
            time.sleep(1)   # another worker still builds or runs the rest
            continue
        what, name = step
        if what == "build":
            if problem := build(name, a, end): missing(name, problem)
            else:
                with lock: waiting.append(name)
        elif fuzz(name, a, max(5, min(SLICE, share, end - time.time())), next(seeds)):
            with lock: waiting.append(name)


# ---- CsCheck and Hedgehog ----

def dotnet_test(name, seconds, **env):
    return sh([DOTNET, "test", "-c", "Release", "--no-build", FRONTEND / "csharp/tests/Vfe.FuzzTests", "--filter", f"FullyQualifiedName~{name}",
               "--logger", "console;verbosity=normal"], FRONTEND / "csharp", seconds, **env)


def campaign(a, end, threads, seed):
    """The properties of Vfe.FuzzTests in turns, new cases each time."""
    out = a.out / "properties"
    shutil.rmtree(out, ignore_errors=True)
    minutes = max(0.1, (end - time.time() - 20) / 60)
    code, text = dotnet_test("ContinuousFuzzCampaignTests", end - time.time() + 120, VFE_FUZZ_MINUTES=f"{minutes:.2f}", VFE_FUZZ_SEED=str(seed),
                             VFE_FUZZ_OUT=str(out), CsCheck_Threads=str(threads))
    (a.out / "properties.log").write_text(text)
    found = sorted((out / "findings").glob("*.txt"))
    for f in found:
        shutil.copy(f, a.out / "failures")
        name, _, rest = f.read_text().partition("\n")
        rest = rest.splitlines()
        fail("TEST", name.removeprefix("FUZZ_FAILURE "), "\n".join([*rest[:120], *(["..."] if len(rest) > 120 else []), f"full text: {a.out / 'failures' / f.name}"]))
    if (running := out / "running.txt").exists():
        fail("HANG" if code is None else "CRASH", "properties", f"while it ran {running.read_text().strip()}\n{text[-3000:]}")
    elif m := re.search(r"(\d+) cases", (out / "fuzz_summary.md").read_text() if (out / "fuzz_summary.md").exists() else ""):
        inputs["properties"] += int(m[1])
        if code and not found: fail("TEST", "properties", text[-3000:])
    else: missing("properties", text or "no output")


def constraints(a, end):
    """The tests of random constraints, again and again. Only the first case of each is the same every time."""
    cases = 1000
    while time.time() < end - 20:
        code, text = dotnet_test("ClassConstraintTests", end - time.time(), VFE_FUZZ_ITER=str(cases), CsCheck_Threads="1")
        inputs["constraints"] += cases * len(re.findall(r"^  Passed ", text, re.M))
        if code == 0: continue
        failed = re.split(r"^(?=  (?:Failed|Passed|Skipped) )", text, flags=re.M)
        failed = [t for t in failed if t.startswith("  Failed ")]
        (a.out / "constraints.log").write_text(text)
        for t in failed:
            fail("TEST", t.split()[1], "Replay: CsCheck_Seed=(the seed below) dotnet test --filter (this name)\n" + t[:6000])
        if not failed and re.search(r"Test Run Aborted|host process crashed", text): fail("CRASH", "constraints", text[-3000:])
        elif not failed and code is not None: missing("constraints", text)
        return


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--minutes", type=float, default=55, help="for everything. Shortening a failure may take 3 minutes more")
    p.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1), help="processors to use")
    p.add_argument("--seed", type=int, default=int(time.time()) % 1_000_000_000)
    p.add_argument("--out", type=Path, default=Path("fuzz-nightly"))
    p.add_argument("--only", default="", help="names of libFuzzer programs, properties, constraints")
    a = p.parse_args()
    a.out = a.out.resolve()
    start = time.time()
    end = start + a.minutes * 60
    only = set(filter(None, a.only.split(",")))
    if unknown := only - {*programs(), "properties", "constraints"}: p.error(f"unknown: {', '.join(unknown)}")
    shutil.rmtree(a.out / "failures", ignore_errors=True)
    (a.out / "failures").mkdir(parents=True)
    say(f"seed {a.seed}, {a.minutes:g} minutes, {a.jobs} jobs")

    names = [n for n in programs() if not only or n in only]
    if names and not shutil.which(CXX):
        for n in names: missing(n, f"{CXX} not found. Set CXX to a clang++ with libFuzzer")
        names = []
    for n in [n for n in names if programs()[n][2]]:
        if lacking := [k for k, v in (("VFE", VFE), ("READER", READER)) if not Path(v or "missing").exists()]:
            missing(n, f"set {' and '.join(lacking)} in the environment")
            names.remove(n)
    tests = [n for n in ("properties", "constraints") if not only or n in only]
    if tests and not list((FRONTEND / "csharp/tests/Vfe.FuzzTests/bin/Release").glob("net*/Vfe.FuzzTests.dll")):
        for n in tests: missing(n, f"no Release build of Vfe.FuzzTests in {FRONTEND}. Set FRONTEND, or build it")
        tests = []

    threads = max(1, a.jobs * 3 // 8) if names else max(1, a.jobs - 1)
    work = []
    if "properties" in tests: work.append(threading.Thread(target=campaign, args=(a, end, threads, a.seed)))
    if "constraints" in tests: work.append(threading.Thread(target=constraints, args=(a, end)))
    if names:
        waiting, pending, seeds = collections.deque(), collections.deque(names), iter(range(a.seed, a.seed + 1_000_000))
        lanes = min(len(names), max(1, a.jobs - ("properties" in tests) * threads - ("constraints" in tests)))
        work += [threading.Thread(target=native, args=(a, end, lanes, waiting, pending, seeds)) for _ in range(lanes)]
    for w in work: w.start()
    for w in work: w.join()

    for n in [*names, *tests]:
        if not inputs[n] and n not in failures and n not in not_run: missing(n, "it had no time to run")
    for n, count in inputs.items(): say(f"{n}: {count:,} cases")
    verdict = "FAIL" if failures else "INCOMPLETE" if not_run else "PASS"
    say(f"FUZZ_RESULT {verdict} {sum(inputs.values()):,} cases in {(time.time() - start) / 60:.1f} minutes, seed {a.seed}, {len(failures)} failures, {len(not_run)} not run")
    (a.out / "summary.txt").write_text("\n".join(lines) + "\n")
    sys.exit({"PASS": 0, "FAIL": 1, "INCOMPLETE": 2}[verdict])


if __name__ == "__main__": main()
