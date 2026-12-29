"""Linux integration test. Build the generator and set VFE and READER as in README.md."""
import os
from pathlib import Path
import subprocess
import tempfile

generator = Path(__file__).resolve().parent / "generator/bin/Release/net11.0/generator.dll"


def run(*args, status=0):
    result = subprocess.run(["dotnet", generator, *args], env=env, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
    assert result.returncode == status, result.stdout
    return result.stdout


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    env = dict(os.environ, VERILATOR=str(root / "no-verilator"))
    design = run("42", "--with", "lookups")
    assert design == run("42", "--with", "lookups")
    assert design == run("42", "--with", "lookups", "--four")
    assert "lookup_grid[row_idx][col_idx].delta" in design
    assert '%p", lookup_fields[row_idx][col_idx]' in design
    assert "lookup_grid" in run("990045", "--size", "0.3")
    original = root / "original.sv"
    original.write_text(design)
    assert run("vary", original, "43") == run("43", "--with", "lookups")

    options = ["--with", "lookups", "--against", "nofold", "--jobs", "2", "--out", root]
    good = run("compare", "41", "44", *options)
    assert "nofold: same 4" in good, good

    four = run("compare", "41", "44", "--with", "lookups", "--against", "four",
               "--jobs", "2", "--out", root)
    assert "four: same 4" in four, four

    # Corrupt one table entry before elaboration. Both models see the same
    # bad data, so a transcript comparison alone would accept this design.
    wrapper = root / "change-cell"
    wrapper.write_text(r'''#!/usr/bin/env python3
import os, re, sys
from pathlib import Path
file = Path("t.sv")
text, count = re.subn(r"(localparam int lookup_int[^=]*= '\{'\{)-?\d+", r"\g<1>9999", file.read_text())
assert count == 1
file.write_text(text)
front = os.environ["REAL_VFE"]
cmd = [os.environ.get("DOTNET", "dotnet"), front] if front.endswith(".dll") else [front]
os.execvp(cmd[0], cmd + sys.argv[1:])
''')
    wrapper.chmod(0o755)
    env.update(REAL_VFE=env["VFE"], VFE=str(wrapper))
    bad = run("compare", "42", "42", *options, status=1)
    assert "42 velosim lookup failed RULE lookup int" in bad and "got 9999 expected" in bad, bad
    assert "9999" in (root / "s42.sv").read_text()
    print(good.strip(), four.strip(), bad.strip(), sep="\n")
