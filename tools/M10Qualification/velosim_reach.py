"""Observe generated failure guards in separate builds of v5.050 Python drivers.

Run from test_regress with output outside the campaign. This diagnostic
does not modify the model or confer any driver or qualification credit.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess

from velosim_results import classify, digest


def guards(header):
    """Locate simple enclosing if statements in the emitter's brace style.

    Line hits measure execution only. Retain unmatched failure sites and
    ignore unrecognized shapes.
    """
    active = []
    sites = []
    pending = None
    for n, line in enumerate(header.splitlines(), 1):
        indent = len(line) - len(line.lstrip())
        # Some drivers report bad values with a display and still finish.
        # Count the enclosing condition separately from the fatal draw check.
        failure = "sv_print(" in line and (
            "Verilog $stop" in line or "Verilog $fatal" in line or
            'FmtArg::str("FAIL:' in line)
        # The emitter gives the generated lambda its own indentation.
        # Only its opening line counts calls. Never count the outer method
        # guard or an internal range check in its place.
        if pending is not None:
            if failure:
                sites.append((n, None))
            # Inline candidate and offset lambdas open and close on the
            # same line. Their invocation can be followed by a bounds check.
            if "}()" in line and "[&]" not in line:
                level, entry = pending
                valid = re.search(r"\}\(\) (?:==|!=) 0x[01]ULL\) != 0\)\) \{$", line)
                if entry is not None:
                    active.append((level, entry if valid else None))
                pending = None
            continue
        # The else arm shares the condition, even when it contains only a stop.
        while active and indent <= active[-1][0]:
            if indent == active[-1][0] and line.strip() == "} else {":
                break
            active.pop()
        if line.lstrip().startswith("if ((static_cast<uint64_t>([&]() -> uint64_t {") and "}()" not in line:
            pending = (indent, n)
            continue
        # A macro can repeat the expression inside the failure message.
        # Its continuation lines must not pop the enclosing condition.
        if (line.lstrip().startswith("vsim_rt::sv_print(false,") and
                "[&]() -> uint64_t {" in line and "}()" not in line):
            pending = (indent, None)
            continue
        if re.fullmatch(r"\s*if \(.*\) \{", line):
            active.append((indent, n))
        if failure:
            sites.append((n, active[-1][1] if active else None))
    return sites


def run(args, directory, limit, log):
    """Bound the entire tool process group and keep diagnostic output local."""
    with (directory / log).open("xb") as output:
        subprocess.run(["timeout", "-k", "3", str(limit), *args], check=True,
                       cwd=directory, stdout=output, stderr=subprocess.STDOUT)


def observe(row, root, destination):
    """Replay a single native host schedule with LLVM source coverage."""
    name = row["id"]
    if not re.fullmatch(r"t_[A-Za-z0-9_]+", name):
        raise ValueError("invalid driver ID")
    if digest(root / "t" / (name + ".py")) != row["driver_sha256"]:
        raise ValueError("changed driver")
    if classify(row) not in ("driver-ok-other", "driver-ok-golden"):
        raise ValueError("requires positive simulation")
    events = row["events"]
    # C# emits the packed graph in its own phase. Keep that event in
    # classify() above so a failed elaboration can never become replayable.
    managed = [e["phase"] for e in events] == ["elaborate", "generate", "native", "simulate"]
    if managed:
        events = events[1:]
    if [e["phase"] for e in events] != ["generate", "native", "simulate"]:
        return dict(status="multiple-builds")
    path = Path("obj_velosim", name, "build0")
    model = root / path
    header = model / "Vt.h"
    # Keep line numbers local to each source. A header can have no
    # guards while its included initial process contains all of them.
    files = [header]
    startup = events[0].get("initial_source_sha256")
    if managed and "--split-initial" in events[0].get("argv", ()):
        opt = events[0]["argv"]
        filename = opt[-2]
        if (opt[-3] != "--split-initial" or opt[-1] != str(path.parent) or
                not re.fullmatch(r"[A-Za-z0-9_]+___024root__build0__Slow\.cpp", filename) or
                "-I" + str(path.parent) not in events[1]["argv"]):
            raise ValueError("invalid initial fragment contract")
        part = model.parent / filename
        included = ('#include "' + filename + '"') in header.read_text().splitlines()
        if startup or included or part.exists():
            if not included or not startup or not part.is_file() or digest(part) != startup:
                raise ValueError("changed initial fragment")
            files.append(part)
    elif startup:
        raise ValueError("missing initial fragment contract")
    groups = [guards(f.read_text()) for f in files]
    sites = [site for group in groups for site in group]
    result = dict(header=digest(header), guards=sites)
    if startup:
        result.update(initial=startup, sources=[f.name for f, group in zip(files, groups) for _ in group])
    if not sites:
        return dict(result, status="no-stop-sites")
    flags = events[1]["argv"]
    includes = []
    function_flags = []
    if managed:
        # The packed reader emits one header referencing the shared runtime.
        # A split-class build needs separate coverage for those fragments.
        if "-fno-inline" in flags:
            if (events[0].get("function_inlining") != "disabled" or
                    "--no-inline" in events[0].get("argv", ())):
                return dict(result, status="split-classes")
            function_flags.append("-fno-inline")
        elif events[0].get("function_inlining") == "disabled":
            raise ValueError("missing function inlining flag")
        includes = [a for a in flags if a.startswith("-I") and Path(a[2:]).is_absolute()]
        if len(includes) != 1 or not (Path(includes[0][2:]) / "velosim_verilated.hpp").is_file():
            raise ValueError("missing or ambiguous C# runtime")
    if startup:
        includes.append("-I" + str(model.parent))
    defines = [a for a in flags if a.startswith("-D")]
    for option in ("TIMING_LOOP", "SELF_DRIVEN", "SIM_TIME", "MULT"):
        if sum(bool(re.fullmatch(r"-DVS_" + option + r"=\d+(?:ULL)?", d)) for d in defines) != 1:
            raise ValueError("missing or ambiguous schedule")
    # A single explicit seed is replayable without an arbitrary argument
    # passthrough. Seed zero delegates to an external entropy source.
    argv = events[2]["argv"]
    extra = argv[1:]
    if extra:
        match = managed and len(extra) == 1 and re.fullmatch(r"\+verilator\+seed\+([1-9][0-9]{0,9})", extra[0])
        if not match or int(match[1]) > 2147483647:
            return dict(result, status="custom-arguments")
        result["seed"] = int(match[1])
    if len(defines) != 4 or argv[:1] != [str(path / "Vt")]:
        return dict(result, status="custom-arguments")
    local = destination / name
    local.mkdir()
    # Preserve relative fixture paths without sharing writable files or logs.
    (local / path.parent).mkdir(parents=True)
    (local / "t").mkdir()
    for fixture in set(re.findall(r'"(t/[\w.-]+\.mem)"', "\n".join(f.read_text() for f in files))):
        if (root / fixture).is_file():
            shutil.copyfile(root / fixture, local / fixture)
    run(["env", "TMPDIR=" + str(local), "clang++-19", "-std=c++20",
         "-O0", "-pthread", "-fprofile-instr-generate", "-fcoverage-mapping",
         "-I" + str(model), *includes, *function_flags, *defines, str(root / "upstream_host.cpp"), "-o", "probe"],
        local, 900, "build.log")
    run(["env", "LLVM_PROFILE_FILE=run.profraw", "./probe", *extra], local, 120, "run.log")
    run(["llvm-profdata-19", "merge", "-sparse", "run.profraw", "-o", "run.profdata"],
        local, 120, "merge.log")
    result["hits"] = []
    for f, group in zip(files, groups):
        if not group:
            continue
        log = "lines.log" if f == header else "initial.log"
        run(["llvm-cov-19", "show", "./probe", "-instr-profile=run.profdata", str(f)],
            local, 120, log)
        counts = {}
        for line in (local / log).read_text().splitlines():
            m = re.match(r"^\s*(\d+)\|\s*(\d+(?:\.\d+)?[kMGT]?)\|", line)
            if m:
                counts[int(m[1])] = m[2]
        result["hits"].extend(counts.get(guard) for _, guard in group)
    if startup and digest(files[-1]) != startup:
        raise ValueError("changed initial fragment")
    result["output_match"] = digest(local / "run.log") == digest(root / path.parent / "vlt_sim.log")
    if digest(header) != result["header"]:
        raise ValueError("changed model")
    return dict(result, status="observed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    parser.add_argument("ids", type=Path)
    options = parser.parse_args()
    root = Path.cwd()
    out = options.destination.resolve()
    if not out.parent.is_dir() or out.is_relative_to(root.parent):
        raise ValueError("use a fresh external output directory")
    out.mkdir()
    with (out / "reach.jsonl").open("x") as log:
        for name in options.ids.read_text().splitlines():
            if not re.fullmatch(r"t_[A-Za-z0-9_]+", name):
                raise ValueError("invalid ID list")
            try:
                row = json.loads((root / "obj_velosim" / name / "velosim.json").read_text())
                if row["id"] != name:
                    raise ValueError("mismatched driver")
                result = observe(row, root, out)
            except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
                result = dict(status="unverified", error=str(error))
            print(json.dumps(dict(id=name, **result)), file=log, flush=True)


if __name__ == "__main__":
    main()
