"""Linux integration test. Set VFE and READER and build the generator first."""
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
    design = run("16", "--with", "system-functions")
    assert design.startswith("// expected SYSTEM ")
    original = root / "original.sv"
    original.write_text(design)
    assert run("vary", original, "26") == run("26", "--with", "system-functions")
    options = ["--with", "system-functions", "--against", "nofold", "--out", root]
    good = run("compare", "16", "16", *options)
    assert "nofold: same 1" in good, good

    four = run("compare", "20", "20", "--with", "system-functions", "--against", "four", "--out", root)
    assert "four: same 1" in four, four

    for flags, partner in [([], "nofold"), (["--four"], "four")]:
        original.write_text(run("30", "--with", "drivers", *flags))
        assert run("vary", original, "31") == run("31", "--with", "drivers", *flags)
        good = run("compare", "30", "31", "--with", "drivers", "--against", partner, "--out", root)
        assert f"{partner}: same 2" in good, good

    # Change the design before elaboration, leaving the expected line intact.
    wrapper = root / "inject"
    wrapper.write_text("""#!/usr/bin/env python3
import os, sys
from pathlib import Path
file = Path("t.sv")
text = file.read_text()
old = os.environ["OLD"]
assert text.count(old) == 1
file.write_text(text.replace(old, os.environ["NEW"]))
front = os.environ["REAL_VFE"]
cmd = [os.environ.get("DOTNET", "dotnet"), front] if front.endswith(".dll") else [front]
os.execvp(cmd[0], cmd + sys.argv[1:])
""")
    wrapper.chmod(0o755)
    env.update(REAL_VFE=env["VFE"], VFE=str(wrapper))
    for seed, old, new in [
        ("16", "$min(x,y)", "$max(x,y)"),
        ("17", "$simtime,", "$simtime + 1,"),
        ("18", "$fopena", "$fopenw"),
        ("19", "u = v;", "u = v + 1;"),
        ("20", "$is_signed(word)", "$is_signed($unsigned(word))"),
        ("21", '$display("SYSTEM', '$display("EXTRA"); $display("SYSTEM'),
    ]:
        env.update(OLD=old, NEW=new)
        failed = run("compare", seed, seed, *options, status=1)
        assert f"{seed} velosim system check failed" in failed, failed
        assert new in (root / f"s{seed}.sv").read_text()
        print(seed, "detected", new)

    for seed, partner, old, new in [
        ("30", "four", "zeros, ones, unknowns);\n      $write", "zeros, unknowns, ones);\n      $write"),
        ("31", "four", "release bus;", "force bus = 1'b1;"),
        ("32", "four", "force bus = 1'bz;", "force bus = 1'bx;"),
        ("36", "nofold", "wire busy = $countdrivers(bus);", "wire busy = 0;"),
    ]:
        env.update(OLD=old, NEW=new)
        failed = run("compare", seed, seed, "--with", "drivers", "--against", partner, "--out", root, status=1)
        assert f"{seed} velosim driver check failed" in failed, failed
        assert new in (root / f"s{seed}.sv").read_text()
        print(seed, "detected", new)
