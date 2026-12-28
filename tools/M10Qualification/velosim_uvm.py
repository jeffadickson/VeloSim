"""Run the UVM 2017 and UVM 2020 checks of the C# path and print one summary line.

The library, its hello test and its C code come from the pinned Verilator v5.050 checkout (test_regress/t/uvm).
The larger testbenches are in uvm/ next to this file. A testbench passes when it compiles, ends with status 0,
prints its own "UVM TEST PASSED" line and the report server counts no error and no fatal.

These checks aren't part of the 2,238-driver inventory: their drivers select only Verilator's own scenario.

    python3 velosim_uvm.py --verilator DIR --cli vfe-cs --reader velosim_csharp_uhdm --out DIR [-j N]

The exit status is 0 when everything passed, 1 when a check failed and 2 when a tool or an input is missing.
"""
import argparse
import concurrent.futures
import csv
import json
import os
from pathlib import Path
import re
import resource
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
LIBRARIES = {"2017": "v2017_1_0", "2020": "v2020_3_1"}
PASSED = "UVM TEST PASSED"


def checks():
    """Every (name, library, DPI, testbench); a testbench without a path is Verilator's own hello test."""
    rows = []
    for year in LIBRARIES:
        for dpi in (False, True):
            rows.append((f"hello-{year}-{'dpi' if dpi else 'nodpi'}", year, dpi, None))
        for bench in sorted((HERE / "uvm").glob("*.sv")):
            rows.append((f"{bench.stem}-{year}", year, False, bench))
    return rows


def verdict(text):
    """The reason why the output of a finished run doesn't count as a pass, or an empty string."""
    counts = {kind: re.findall(rf"^{kind} :\s+(\d+)\s*$", text, re.M) for kind in ("UVM_ERROR", "UVM_FATAL")}
    for kind, values in counts.items():
        if len(values) != 1:
            return f"no report summary for {kind}"
        if int(values[0]):
            first = re.search(rf"^{kind} (?!:).*", text, re.M)
            return f"{values[0]} {kind}: " + (first[0] if first else "")
    return "" if PASSED in text else f"the testbench didn't print {PASSED}"


class Failed(Exception):
    """A step that ended the check, with the kind of failure and one line about it."""


def step(kind, command, log, limit, cwd=None):
    # The reader and the elaborator recurse over the design, so they get the largest stack the system allows.
    def stack():
        hard = resource.getrlimit(resource.RLIMIT_STACK)[1]
        resource.setrlimit(resource.RLIMIT_STACK, (hard, hard))
    with open(log, "wb") as out:
        try:
            status = subprocess.run([str(word) for word in command], stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                                    cwd=cwd, timeout=limit, check=False, preexec_fn=stack).returncode
        except subprocess.TimeoutExpired:
            raise Failed(kind + "-timeout", f"no end after {limit} s") from None
    text = Path(log).read_text(encoding="utf-8", errors="replace")
    if status < 0:
        raise Failed("crash", f"{kind} ended by signal {-status}")
    if status:
        lines = [line for line in text.splitlines() if re.search(r"error|VSIM_|unresolved|FATAL", line, re.I)]
        raise Failed(kind, f"status {status}: " + (lines or text.splitlines()[-1:] or [""])[0][:300])
    return text


def run(row, args):
    name, year, dpi, bench = row
    out, start = args.out / name, time.monotonic()
    out.mkdir()
    tests, library = args.verilator / "test_regress", LIBRARIES[year]
    result = dict(id=name, status="pass", kind="", detail="")
    try:
        front_end = [args.dotnet, args.cli] if args.cli.suffix == ".dll" else [args.cli]
        elaborate = [*front_end, "--single-unit", "--shortreal-as-real", "--no-skip-identical", "-It", "-It/uvm",
                     *(["-D", "VERILATOR", "-D", "verilator"] if dpi else []), "--uhdm", out / "source.uhdm",
                     f"t/uvm/uvm_pkg_all_{library}_{'dpi' if dpi else 'nodpi'}.svh", bench or "t/t_uvm_hello.v"]
        step("elaborate", elaborate, out / "elaborate.log", 300, tests)
        generate = [args.reader, out / "source.uhdm", out / "Vt.h", "--self-driven"]
        if dpi:
            generate += ["--vpi", "Verilator", "--dpi-hdr", out / "Vt__Dpi.h"]
        step("generate", generate, out / "generate.log", 300)
        # The upstream drivers build UVM without optimization too: it takes most of the time and the runs are short.
        compiler = [args.cxx, "-std=c++26", "-O0", "-w", "-pthread", f"-I{out}", f"-I{args.runtime}"]
        host = ["-DVS_TIMING_LOOP=1", "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL", "-DVS_SELF_DRIVEN=1"]
        objects = []
        if dpi:
            import velosim_vpi
            velosim_vpi.write_headers(out, "Vt")
            compiler += ["-DVERILATOR=1", "-DVELOSIM_VPI_OBJECTS", "-DVELOSIM_STOP_EXITS"]
            compiler.append(f"-I{args.verilator / 'include/vltstd'}")  # The library's C code includes veriuser.h.
            host = ["-DVS_VPI_HOST=1"]
            objects = [out / "uvm_dpi.o"]
            step("application", [*compiler, "-c", tests / f"t/uvm/{library}/dpi/uvm_dpi.cc", "-o", objects[0]],
                 out / "application.log", 600)
        # Divided models finish sooner, but take twice the work. That pays only with idle processors for each check.
        spare = (os.cpu_count() or 1) // min(args.j, args.checks)
        tool = args.reader.with_name("velosim_build")
        os.environ.setdefault("VELOSIM_CACHE_SIZE", "0")  # Compile for real, as velosim_builds.divided() does.
        divide = [tool, "--model", out / "Vt.h", "-j", str(spare), "--"] if spare > 2 and tool.is_file() else []
        step("native", [*divide, *compiler, *host, HERE / "upstream_host.cpp", *objects, "-ldl", "-o", out / "Vt"],
             out / "native.log", 1200)
        text = step("simulate", [out / "Vt", "+UVM_NO_RELNOTES"], out / "run.log", 300)
        reason = verdict(text)
        if reason:
            raise Failed("verdict", reason)
    except Failed as failure:
        result.update(status="fail", kind=failure.args[0], detail=failure.args[1])
    result["seconds"] = round(time.monotonic() - start, 1)
    if not args.keep:
        for path in (out / "Vt", out / "source.uhdm", out / "uvm_dpi.o"):
            path.unlink(missing_ok=True)
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    env = os.environ.get
    parser.add_argument("--verilator", type=Path, required=True, help="Verilator v5.050 source checkout")
    parser.add_argument("--cli", type=Path, default=env("VELOSIM_CSHARP_CLI"), help="vfe-cs, or vfe-cs.dll (Release)")
    parser.add_argument("--reader", type=Path, default=env("VELOSIM_CSHARP_READER"), help="velosim_csharp_uhdm")
    parser.add_argument("--runtime", type=Path, default=HERE.parents[1] / "native/compiler", help="runtime headers")
    parser.add_argument("--dotnet", default=env("VELOSIM_CSHARP_DOTNET", "dotnet"))
    parser.add_argument("--cxx", default="clang++-19")
    parser.add_argument("--out", type=Path, required=True, help="new folder for logs, results.csv and results.json")
    parser.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="checks at the same time")
    parser.add_argument("--only", default="", help="regular expression that selects checks by name")
    parser.add_argument("--keep", action="store_true", help="keep the simulators and the graphs")
    args = parser.parse_args(argv)
    missing = [str(path) for path in (args.cli, args.reader, args.runtime / "velosim_verilated.hpp",
                                      args.verilator / "test_regress/t/uvm") if not path or not Path(path).exists()]
    tools = [args.dotnet, args.cxx] if str(args.cli).endswith(".dll") else [args.cxx]
    missing += [tool for tool in tools if not shutil.which(tool)]
    rows = [row for row in checks() if re.search(args.only, row[0])]
    if missing or not rows:
        print("UVM: not run, missing " + (", ".join(missing) or "a check that matches --only"))
        return 2
    for name in ("cli", "reader", "runtime", "verilator", "out"):
        setattr(args, name, Path(getattr(args, name)).resolve())
    args.checks = len(rows)
    args.out.mkdir(parents=True)  # Never mix with the results of an earlier run.
    start = time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        results = []
        for result in pool.map(lambda row: run(row, args), rows):
            results.append(result)
            print(f"{result['status']:4} {result['id']:20} {result['seconds']:6.1f} s  {result['kind']} {result['detail']}".rstrip(), flush=True)
    passed = sum(result["status"] == "pass" for result in results)
    crashed = sum(result["kind"] == "crash" for result in results)
    summary = dict(total=len(results), passed=passed, failed=len(results) - passed, crashed=crashed,
                   seconds=round(time.monotonic() - start, 1))
    with open(args.out / "results.csv", "w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, ["id", "status", "kind", "detail", "seconds"])
        writer.writeheader()
        writer.writerows(results)
    (args.out / "results.json").write_text(json.dumps(dict(summary=summary, checks=results), indent=1) + "\n", encoding="utf-8")
    print(f"UVM: {passed} of {len(results)} pass, {len(results) - passed} fail, {crashed} crash ({summary['seconds']:.0f} s)")
    return int(passed != len(results))


if __name__ == "__main__":
    sys.exit(main())
