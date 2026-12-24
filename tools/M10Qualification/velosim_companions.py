"""Exercise observable companions to v5.050 elaboration and time-zero drivers.

Use only on an isolated copy of test_regress with the matching velosim_cc.
Never touch upstream sources or count these companions as gate outcomes.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess


def variants():
    """Emit additional checks in separate sources with known original widths."""
    for suffix, alias, width in [("", "p0_rq2_t", 16), ("6", "rq_t", 16),
                                 ("_mod1", "bus_rq_t", 16),
                                 ("_mpkg4", "cc_index_t", 2), ("_mpkg5", "cc_index_t", 2)]:
        path = Path("t/t_lparam_assign_iface_typedef_nested" + suffix + ".v")
        anchor = r"localparam type " + alias + r"\s*=\s*[^;]+;"
        insert = f'\n  {alias} sample_width;\n  initial $display("width=%0d", $bits(sample_width));'
        code, matches = re.subn(anchor, lambda m: m.group() + insert, path.read_text())
        if matches != 1:
            raise ValueError(path)
        yield path, code, [f"width={width}"], []
    for index, bits in [(5, "01"), (6, "111"), (7, "111111"), (8, "00"),
                        (9, "00"), (10, "0"), (11, "0")]:
        path = Path(f"t/t_interface_gen{index}.v")
        code = path.read_text()
        # Allow all child initial blocks to run before the top-level finish.
        code, matches = re.subn(r'(\s+)(\$write\("\*-\* All Finished)', r'\1#2;\1\2', code)
        if matches != 1:
            raise ValueError(path)
        if index == 6:
            code = code.replace("assign my_intf.val = '1;",
                                "assign my_intf.val = '1;\n      initial $display(\"bit=%d\",my_intf.val);")
        else:
            code = code.replace('"%m %d"', '"bit=%d"')
        yield path, code, sorted("bit=" + b for b in bits), ["-fno-inline"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    directory = parser.parse_args().out.resolve()
    if not directory.parent.is_dir() or directory.is_relative_to(Path.cwd().parent):
        raise ValueError("use a fresh external output directory")
    directory.mkdir()
    with (directory / "results.jsonl").open("x") as report:
        for source, text, expected, flags in variants():
            folder = directory / source.stem
            folder.mkdir()
            fixture = folder / "observe.sv"
            fixture.write_text(text)
            command = ["timeout", "-k", "3", "1200", "./velosim_cc", "--binary",
                       "--verilator-compat", "--timing", "--prefix", "Vt", *flags, "--Mdir", str(folder / "build"), str(fixture)]
            with (folder / "build.log").open("xb") as log:
                rc = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT).returncode
            row = dict(source=str(source), original=hashlib.sha256(source.read_bytes()).hexdigest(),
                       fixture=hashlib.sha256(fixture.read_bytes()).hexdigest(), expected=expected, build=rc)
            if rc == 0:
                result = subprocess.run(["timeout", "-k", "3", "120", str(folder / "build/Vt")],
                                        cwd=folder, capture_output=True, text=True)
                (folder / "out").write_text(result.stdout)
                (folder / "err").write_text(result.stderr)
                actual = sorted(line for line in result.stdout.splitlines()
                                if line.startswith(("width=", "bit=")))
                row.update(exit=result.returncode, actual=actual,
                           match=result.returncode == 0 and actual == expected)
            print(json.dumps(row), file=report, flush=True)


if __name__ == "__main__":
    main()
