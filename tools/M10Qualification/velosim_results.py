"""Reconcile native Python driver evidence against upstream scenario selection."""
import collections
import csv
import json
import os
from pathlib import Path
import types

from velosim_backend import digest


def inventory():
    """Reuse the exact scheduler prefilter, including multi-scenario drivers."""
    import velosim_driver as driver
    driver.Args = types.SimpleNamespace(test_dirs=["t"])
    files = sorted(Path("t").glob("t_*.py"))
    tests = {f.stem: digest(f) for f in files
             if {"simulator", "simulator_st"} & driver.VlTest._prefilter_scenario(str(f)).keys()}
    if (len(files), len(tests)) != (4068, 2238):
        raise ValueError("unexpected upstream inventory")
    return tests


def classify(row):
    """Separate transport, contract and verdict evidence from semantic credit."""
    events = row["events"]
    if row["forced"]:
        return "forced"
    if any(event["status"] in (124, 137) or event.get("signal") == 9 for event in events):
        return "timeout-or-kill"
    if any(event.get("signal") is not None for event in events):
        return "signal-termination"
    if row["error"]:
        if events and events[-1]["status"] == 0 and events[-1]["checks"].get("expect_filename"):
            return "expectation-or-driver-failure"
        return row["phase"] + "-failure"
    if row.get("not_applicable") or row.get("intentional_difference"):
        # Only a check of Verilator's internals or its own refusal is left. The
        # design was built, and run where it can finish, without a problem.
        clean = all(e["status"] == int(bool(e["checks"].get("fails"))) or e.get("known_difference") for e in events)
        # A listed refusal of illegal code ends the driver before there is a model.
        built = any(e["phase"] == "native" or e["phase"] in ("elaborate", "generate") and e.get("known_difference") for e in events)
        if not clean or not built or row["driver_ok"]:
            return "unexpected-status"
        return "not-applicable" if row.get("not_applicable") else "intentional-difference"
    if row["skip"]:
        return "skip"
    if not row["driver_ok"]:
        return "no-verdict"
    runs = [event for event in events if event["phase"] == "simulate"]
    if not runs:
        return "no-simulation"
    if any(e["status"] != int(bool(e["checks"].get("fails"))) for e in events):
        return "unexpected-status"
    if any(e["checks"].get("fails") for e in runs):
        return "driver-ok-negative"
    if any(e["checks"].get("expect_filename") for e in runs):
        return "driver-ok-golden"
    return "driver-ok-other"


def reconcile(tests, root):
    """Preserve missing or invalid rows. Never substitute a retry or infer a pass."""
    unexpected = {p.parent.name for p in root.glob("*/velosim.json")} - tests.keys()
    if unexpected:
        raise ValueError(f"unexpected IDs {sorted(unexpected)}")
    for name, sha in tests.items():
        path = root / name / "velosim.json"
        row = dict(id=name, driver_sha256=sha, qualified=False, events=[], kind="missing")
        if path.exists():
            try:
                raw = json.loads(path.read_text())
                if raw["id"] != name or raw["driver_sha256"] != sha or raw["qualified"] is not False:
                    raise ValueError("mismatched provenance")
                kind = classify(raw)
                row = dict(raw, kind=kind)
            except (KeyError, ValueError, TypeError, AttributeError) as exc:
                row.update(kind="invalid", error=str(exc))
        yield row


def front_end_files(root):
    """The files of the C# front end in a campaign: vfe-cs.dll with its libraries, or the native program alone."""
    cli = "csharp/cli/"
    if not (root / cli / "vfe-cs.dll").exists():
        for name in ("vfe-cs", "vfe-cs.exe"):
            if (root / cli / name).exists():
                return (cli + name,)
    return tuple(cli + name for name in ("vfe-cs.dll", "Vfe.dll", "RailwayForge.dll", "vfe-cs.deps.json",
                                         "vfe-cs.runtimeconfig.json"))


def campaign_backend(root, env):
    """Tie the selected adapter to this extraction's actual compiler inputs."""
    if "VELOSIM_CSHARP_CLI" not in env:
        return "native"
    targets = {"CLI": front_end_files(root)[0], "READER": "csharp/reader", "RUNTIME": "csharp/runtime"}
    for name, relative in targets.items():
        key = "VELOSIM_CSHARP_" + name
        if not env.get(key) or Path(env[key]).resolve() != (root / relative).resolve():
            raise ValueError(f"{key} must identify the campaign snapshot")
    return "csharp"


def campaign_hashes(root, backend):
    """Use fixed local paths, never paths supplied by a stored summary."""
    files = ["driver.py", "velosim_backend.py", "upstream_host.cpp", "velosim_driver.py", "input.vc"]
    # Campaigns before these lists existed have no such files.
    files.extend(name for name in ("velosim_internals.py", "velosim_differences.py") if (root / name).exists())
    if backend == "native":
        files.append("velosim_cc")
    elif backend == "csharp":
        files.extend(("csharp/reader", *front_end_files(root), "csharp/runtime/velosim_lv.hpp",
                      "csharp/runtime/velosim_vpi_decls.h", "csharp/runtime/velosim_verilated.hpp"))
        # A run made before the solver, the log, the vectors or RailwayForge's part existed has no such file.
        files.extend(name for name in ("csharp/runtime/velosim_solver.hpp", "csharp/runtime/velosim_log.hpp",
                                      "csharp/runtime/velosim_files.hpp", "csharp/runtime/velosim_railway.hpp", "csharp/runtime/velosim_simd.hpp") if (root / name).exists())
    else:
        raise ValueError("unknown compiler backend")
    # Only VPI and SystemC drivers need these. A run without them refuses such drivers, and their absence shows in the summary.
    files.extend(name for name in ("velosim_vpi.py", "csharp/runtime/velosim_vpi_objects.hpp",
                                      "velosim_sc.py", "csharp/runtime/velosim_systemc.hpp") if (root / name).exists())
    return {name: digest(root / name) for name in files}


def verdicts(rows):
    """Counts that add up to the inventory. Only driver_ok is a pass."""
    passed = sum(r.get("driver_ok") is True for r in rows)
    skipped = sum(r["kind"] == "skip" for r in rows)
    other = sum(r["kind"] == "not-applicable" for r in rows)
    differ = sum(r["kind"] == "intentional-difference" for r in rows)
    return dict(passed=passed, failed=len(rows) - passed - skipped - other - differ,
                skipped=skipped, not_applicable=other, intentional_difference=differ)


def main():
    backend = campaign_backend(Path.cwd(), os.environ)
    rows = list(reconcile(inventory(), Path("obj_velosim")))
    summary = dict(selected=len(rows), qualified=0, **verdicts(rows),
                   driver_ok=sum(r.get("driver_ok") is True for r in rows),
                   simulated=sum(any(e["phase"] == "simulate" for e in r["events"]) for r in rows),
                   counts=dict(sorted(collections.Counter(r["kind"] for r in rows).items())),
                   backend=backend, hashes=campaign_hashes(Path.cwd(), backend))
    print(json.dumps(summary, indent=2))
    with open("../drivers.jsonl", "x") as raw, open("../drivers.csv", "x", newline="") as table:
        writer = csv.writer(table, lineterminator="\n")
        writer.writerow(["id", "kind", "driver_ok", "seconds", "simulations", "qualified"])
        for r in rows:
            raw.write(json.dumps(r) + "\n")
            writer.writerow([r["id"], r["kind"], r.get("driver_ok"), r.get("seconds"),
                             sum(e["phase"] == "simulate" for e in r["events"]), False])
    if any(r["kind"] in ("missing", "invalid") for r in rows):
        raise SystemExit("incomplete evidence")


if __name__ == "__main__":
    main()
