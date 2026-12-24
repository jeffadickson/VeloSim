"""Index first reported generation errors without changing driver verdicts.

Run in a staged v5.050 test_regress directory. Groups describe diagnostics,
not proven causes. Keep IDs so each inference can be checked against source.
"""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re

from velosim_compare import load_run
from velosim_results import digest, inventory


def diagnostic(log):
    """Keep the specific reason behind generic unsupported wrappers."""
    lines = log.splitlines()
    if not lines:
        return "empty log"
    # The packed reader prints graph counts before lowering. For this
    # stream, a later error: line may be cascading. Preserve the first
    # diagnostic, including operand kind, method, and numeric VPI codes.
    if re.fullmatch(r"classes=\d+ calls=\d+ tasks=\d+", lines[0]):
        message = next((line.strip() for line in lines[1:] if line.strip()), "")
        if not message:
            return "missing generation diagnostic"
        message = re.sub(r"^VSIM_UNSUPPORTED .+?:\d+:\d+ ", "", message)
        message = re.sub(r" at line \d+$", "", message)
        return re.sub(r"'[^']+'", "<name>", message)
    msg = next((x for x in lines if "error:" in x), lines[0])
    msg = re.sub(r"^.*?:\d+:\d+: error: ", "parser: ", msg)
    msg = re.sub(r"^codegen error: VSIM_UNSUPPORTED .*?:\d+:\d+:? ", "unsupported: ", msg)
    msg = re.split(r" t/| \d+| `", msg)[0]
    if not msg.startswith("codegen error: unresolved function call"):
        msg = msg.split(" '")[0]
    return msg.strip()


def group(root, rows):
    """Reject missing or misattributed logs instead of guessing a cause."""
    groups = defaultdict(list)
    for name, row in sorted(rows.items()):
        if row["kind"] != "generate-failure":
            continue
        event = next((e for e in row["events"] if e["phase"] == "generate" and e["status"]), None)
        if event is None:
            raise ValueError(f"missing failed generation for {name}")
        path = (root / event["log"]).resolve()
        if not path.is_relative_to(root.resolve() / "obj_velosim" / name):
            raise ValueError(f"unexpected log for {name}")
        groups[diagnostic(path.read_text(errors="replace"))].append(name)
    return [dict(message=k, count=len(v), drivers=v)
            for k, v in sorted(groups.items(), key=lambda item: (-len(item[1]), item[0]))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path)
    folder = parser.parse_args().campaign
    rows, summary = load_run(folder, inventory())
    groups = group(folder / "test_regress", rows)
    print(json.dumps(dict(ledger=digest(folder / "drivers.jsonl"),
                          selected=summary["selected"], groups=groups), indent=2))


if __name__ == "__main__":
    main()
