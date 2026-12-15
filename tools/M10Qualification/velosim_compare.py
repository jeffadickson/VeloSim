"""Compare complete v5.050 Python driver campaigns without combining attempts.

Run from a prepared test_regress directory. Driver acceptance and semantic
qualification are independent. An outcome delta never grants semantic credit.
"""
import argparse
from collections import Counter
import json
from pathlib import Path

from velosim_results import classify, digest, inventory


def load_run(folder, expected):
    """Require a single complete, unchanged upstream inventory and ledger."""
    summary = json.loads((folder / "summary.json").read_text())
    rows = {}
    for line in (folder / "drivers.jsonl").read_text().splitlines():
        row = json.loads(line)
        name = row["id"]
        if name in rows or name not in expected or expected[name] != row["driver_sha256"]:
            raise ValueError(f"duplicate or changed driver {name}")
        if row["qualified"] is not False or type(row["driver_ok"]) is not bool:
            raise ValueError(f"unexpected qualification or verdict type {name}")
        if row["kind"] != classify(row):
            raise ValueError(f"inconsistent classification {name}")
        rows[name] = row
    if rows.keys() != expected.keys():
        raise ValueError("incomplete inventory")
    totals = dict(selected=len(rows), qualified=0,
                  driver_ok=sum(r["driver_ok"] for r in rows.values()),
                  simulated=sum(any(e["phase"] == "simulate" for e in r["events"]) for r in rows.values()),
                  counts=dict(Counter(r["kind"] for r in rows.values())))
    if any(summary[k] != v for k, v in totals.items()):
        raise ValueError("summary does not match driver evidence")
    for file in ("driver.py", "velosim_backend.py", "velosim_driver.py",
                 "velosim_cc", "upstream_host.cpp", "input.vc"):
        if summary["hashes"][file] != digest(folder / "test_regress" / file):
            raise ValueError(f"changed campaign input {file}")
    return rows, summary


def simulated(row):
    """Only classified simulator verdicts enter the simulated-success delta."""
    return row["driver_ok"] and row["kind"] in (
        "driver-ok-negative", "driver-ok-golden", "driver-ok-other")


def compare(before, after):
    """Separate newly simulated, lost, and non-simulation verdict changes."""
    if before.keys() != after.keys():
        raise ValueError("inventory mismatch")
    changes = []
    shifts = Counter()
    limits = {}
    for name in sorted(after):
        old, new = before[name], after[name]
        if old["driver_sha256"] != new["driver_sha256"]:
            raise ValueError(f"changed driver {name}")
        for e in new["events"]:
            limits.setdefault(e["phase"], set()).add(e["timeout_seconds"])
        shifts[old["kind"], new["kind"]] += 1
        delta = int(simulated(new)) - int(simulated(old))
        verdict = int(new["driver_ok"]) - int(old["driver_ok"])
        if delta or verdict:
            changes.append(dict(id=name, before=old["kind"], after=new["kind"],
                                framework=verdict, simulated=delta))
    return dict(identicalIdsAndHashes=len(after), qualified=0,
                beforeSimulated=sum(map(simulated, before.values())),
                afterSimulated=sum(map(simulated, after.values())),
                newSimulations=sum(x["simulated"] > 0 for x in changes),
                lostSimulations=sum(x["simulated"] < 0 for x in changes),
                phaseLimits={k: sorted(v) for k, v in limits.items()},
                transitions=[[a, b, n] for (a, b), n in sorted(shifts.items())],
                changes=changes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("current", type=Path)
    args = parser.parse_args()
    expected = inventory()
    before, old = load_run(args.baseline, expected)
    after, new = load_run(args.current, expected)
    for file in ("driver.py", "input.vc"):
        if old["hashes"][file] != new["hashes"][file]:
            raise ValueError(f"changed upstream {file}")
    report = compare(before, after)
    for label, folder, summary in (("baseline", args.baseline, old), ("current", args.current, new)):
        report[label] = dict(summary=summary, ledger=digest(folder / "drivers.jsonl"))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
