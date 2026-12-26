#!/usr/bin/env python3
"""Runs the drivers that Verilator v5.050 keeps for itself (scenarios vlt, vlt_all and vltmt) and that VeloSim can run too.

    nightly.py --tests VERILATOR/test_regress --out NEW_FOLDER [--jobs 4] [--minutes 20] [--until 7:30] [NAME ...]

The campaign's 2,238 drivers don't include these, and this has its own count. It works in a copy in NEW_FOLDER and changes
nothing outside of it, so it can't affect a campaign. Run it last. Set in the environment, as for the campaign:

    VELOSIM_CSHARP_CLI, VELOSIM_CSHARP_READER, VELOSIM_CSHARP_RUNTIME, VELOSIM_CSHARP_DOTNET, VERILATOR_ROOT, CXX

expected.csv names the drivers. `pass` has to pass. `differs` has to end with exactly the recorded output (sha256 of
the simulation's log, or of the message when the design is refused), because VeloSim differs from Verilator on purpose there.
--until is a local time: past it the step does nothing, and it never runs beyond it or longer than --minutes.

The last line is one of these, with exit code 0, 1, 2 or 0:

    VLT_RESULT PASS ...          every driver ended as expected
    VLT_RESULT FAIL ...          at least one didn't, each has a VLT_FAILURE or VLT_CRASH line
    VLT_RESULT INCOMPLETE ...    no failure, but something didn't run, each has a VLT_NOT_RUN line
    VLT_RESULT SKIPPED ...       it was too late to start
"""
import argparse, collections, csv, datetime, hashlib, json, os, re, shutil, signal, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ADAPTER = HERE.parent / "M10Qualification"
SETTINGS = ("VELOSIM_CSHARP_CLI", "VELOSIM_CSHARP_READER", "VELOSIM_CSHARP_RUNTIME", "VELOSIM_CSHARP_DOTNET", "VERILATOR_ROOT")
# Added to the copy of the driver only. The four-state driver divides by zero, as t_math_div does.
ANCHOR = "velosim_backend.install(globals())\n"
CHANGES = ANCHOR + ('All_Scenarios["velosim"] += ["vlt", "vlt_all", "vltmt"]\n'
                    'velosim_backend.FOUR_STATE |= {"t_math_div_noexpand"}\n')
# What the machine lacks. A missing header of VeloSim's own is a failure.
MISSING_TOOL = re.compile(r"VSIM_TOOL: .*|fatal error: '?(?:veriuser|acc_user|_pli_types)\.h'?(?: file not found|: No such file or directory)")


def finish(verdict, text, code):
    print(f"VLT_RESULT {verdict} {text}", flush=True)
    raise SystemExit(code)


def prepare(tests, out):
    """A fresh copy of the tests with the adapter, whose driver also takes Verilator's own scenarios."""
    shutil.copytree(tests, out, symlinks=True, ignore=shutil.ignore_patterns("obj_*", "velosim*", "__pycache__"))
    for source in [*ADAPTER.glob("*.py"), ADAPTER / "upstream_host.cpp"]:
        shutil.copy(source, out)
    subprocess.run([sys.executable, "velosim_backend.py"], cwd=out, check=True)
    driver = out / "velosim_driver.py"
    text = driver.read_text()
    if text.count(ANCHOR) != 1:
        raise ValueError("velosim_driver.py doesn't install the adapter where expected")
    driver.write_text(text.replace(ANCHOR, CHANGES))


def outcome(folder):
    """pass, differs, crash, missing or not-run, with the checksum of the output and the text to show."""
    try:
        row = json.loads((folder / "velosim.json").read_text())
    except (OSError, ValueError):
        return "not-run", "", "no result"
    error = row.get("error") or ""
    if row.get("skip"):
        return "not-run", "", str(row["skip"])
    if any(e.get("signal") is not None or e.get("status") in (134, 136, 138, 139) for e in row["events"]):
        return "crash", "", error
    if row.get("driver_ok"):
        return "pass", "", ""
    tool = MISSING_TOOL.search(error)
    if tool:
        return "not-run", "", tool.group()
    log = folder / "vlt_sim.log"
    # Without a simulation, the front end's messages count. The command before them has paths of this machine.
    output = log.read_bytes() if log.exists() else "\n".join(re.findall(r"(?:elaboration error: |t/\S+: error: ).*", error)).encode()
    return "differs", hashlib.sha256(output).hexdigest() if output else "", error


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--tests", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--minutes", type=float, default=20)
    p.add_argument("--until", type=lambda t: datetime.datetime.strptime(t, "%H:%M").time())
    p.add_argument("--expected", type=Path, default=HERE / "expected.csv")
    p.add_argument("names", nargs="*")
    a = p.parse_args()
    with open(a.expected, newline="") as f:
        expected = {r["driver"]: r for r in csv.DictReader(f)}
    if set(a.names) - expected.keys():
        finish("INCOMPLETE", f"unknown drivers: {' '.join(sorted(set(a.names) - expected.keys()))}", 2)
    names = sorted(a.names or expected)
    seconds = a.minutes * 60
    if a.until:
        now = datetime.datetime.now()
        # A nightly starts and ends in the same morning.
        seconds = min(seconds, (datetime.datetime.combine(now.date(), a.until) - now).total_seconds())
        if seconds < 60:
            finish("SKIPPED", f"it is {now:%H:%M}, and this had to end by {a.until:%H:%M}", 0)
    unset = [s for s in SETTINGS if not os.environ.get(s)]
    if unset:
        finish("INCOMPLETE", f"not set: {' '.join(unset)}", 2)
    start = time.time()
    out = a.out.resolve()
    try:
        prepare(a.tests.resolve(), out)
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        finish("INCOMPLETE", f"the copy of the tests couldn't be made: {exc}", 2)
    env = dict(os.environ, SYSTEMC_DISABLE_COPYRIGHT_MESSAGE="1")
    # Named drivers only: without names, the driver would start the whole campaign.
    command = [sys.executable, "-u", "velosim_driver.py", "--velosim", "-j", str(a.jobs), *(f"t/{n}.py" for n in names)]
    late = False
    with open(out / "nightly.log", "wb") as log:
        run = subprocess.Popen(command, cwd=out, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            run.wait(timeout=max(1, seconds - (time.time() - start)))
        except subprocess.TimeoutExpired:
            late = True
        finally:
            try:
                os.killpg(run.pid, signal.SIGKILL)  # Also models that outlive the driver.
            except ProcessLookupError:
                pass
            run.wait()
    counts = collections.Counter()
    for name in names:
        want = expected[name]
        got, digest, text = outcome(out / "obj_velosim" / name)
        text = " ".join(text.split())[-300:]
        if got == "not-run":
            print(f"VLT_NOT_RUN {name}: {'the time was up' if late and text == 'no result' else text}")
        elif got == "crash":
            print(f"VLT_CRASH {name}: {text}")
        elif got != want["result"] or digest != want["sha256"]:
            print(f"VLT_FAILURE {name}: expected {want['result']}, got {'another output' if got == want['result'] else got} {digest} {text}")
            got = "failure"
        counts[got] += 1
    summary = (f"{len(names)} drivers: {counts['pass']} pass, {counts['differs']} differ on purpose, {counts['failure']} fail, "
               f"{counts['crash']} crash, {counts['not-run']} not run, {(time.time() - start) / 60:.1f} min")
    if counts["failure"] or counts["crash"]:
        finish("FAIL", summary, 1)
    if counts["not-run"]:
        finish("INCOMPLETE", summary, 2)
    finish("PASS", summary, 0)


if __name__ == "__main__":
    main()
