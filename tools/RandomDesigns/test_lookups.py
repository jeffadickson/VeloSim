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
    assert "RULE lookup mixed table" in design
    assert "lookup_grid[row_idx][col_idx].delta" in design
    assert '%p", lookup_fields[row_idx][col_idx]' in design
    assert "lookup_grid" in run("990045", "--size", "0.3")
    original = root / "original.sv"
    original.write_text(design)
    assert run("vary", original, "43") == run("43", "--with", "lookups")

    assert run("42", "--with", "objects").startswith("// random design,")
    objects = run("42", "--with", "mixed-records")
    assert objects == run("42", "--with", "mixed-records", "--four")
    assert "RULE lookup object member" in objects
    original.write_text(objects)
    assert run("vary", original, "43") == run("43", "--with", "mixed-records")

    options = ["--with", "lookups", "--against", "nofold", "--jobs", "2", "--out", root]
    good = run("compare", "41", "44", *options)
    assert "nofold: same 4" in good, good

    four = run("compare", "41", "44", "--with", "lookups", "--against", "four",
               "--jobs", "2", "--out", root)
    assert "four: same 4" in four, four

    object_options = ["--with", "mixed-records", "--against", "nofold", "--jobs", "2", "--out", root]
    live = run("compare", "41", "44", *object_options)
    assert "nofold: same 4" in live, live

    both = run("compare", "41", "44", "--with", "mixed-records", "--against", "four",
               "--jobs", "2", "--out", root)
    assert "four: same 4" in both, both

    refs = run("56", "--with", "array-refs")
    original.write_text(refs)
    assert run("vary", original, "57") == run("57", "--with", "array-refs")
    ref_options = ["--with", "array-refs", "--against", "nofold", "--jobs", "2", "--out", root]
    assert "nofold: same 4" in run("compare", "56", "59", *ref_options)

    # Corrupt one table entry before elaboration. Both models see the same
    # bad data, so a transcript comparison alone would accept this design.
    wrapper = root / "change-cell"
    wrapper.write_text(r'''#!/usr/bin/env python3
import os, re, sys
from pathlib import Path
file = Path("t.sv")
if os.environ.get("CALL_FAULT") == "function":
    text, count = re.subn(r"lookup_answer = lookup_calc\(lookup_take", "lookup_counter++; lookup_answer = lookup_calc(lookup_take", file.read_text())
elif os.environ.get("CALL_FAULT") == "method":
    text, count = re.subn(r"int y = x \+ total", "int y = x", file.read_text())
elif os.environ.get("CALL_FAULT") == "dispatch":
    text, count = re.subn("virtual function int score", "function int score", file.read_text())
elif os.environ.get("CALL_FAULT") == "binding":
    text, count = re.subn(r"int b = a \+ value", "int b = a + 0", file.read_text())
elif os.environ.get("CALL_FAULT") == "output":
    text, count = re.subn("dst = amount;", "dst = delta;", file.read_text())
elif os.environ.get("CALL_FAULT") == "inout":
    text, count = re.subn(r"acc = acc \+ delta;", "acc = delta;", file.read_text())
elif os.environ.get("CALL_FAULT") == "task-count":
    text, count = re.subn(r"lookup_update\(lookup_counter\+\+\);", "lookup_update(lookup_counter);", file.read_text())
elif os.environ.get("CALL_FAULT") == "index":
    text, count = re.subn(r"lookup_src\[lookup_j\+\+\]\);", "lookup_src[lookup_j++]); lookup_j++;", file.read_text())
elif os.environ.get("CALL_FAULT") == "alias":
    text, count = re.subn(r"lookup_alias\(lookup_acc, lookup_acc,", "lookup_alias(lookup_acc, lookup_other,", file.read_text())
elif os.environ.get("CALL_FAULT") == "ref":
    text, count = re.subn(r"lookup_pair\(lookup_src\[lookup_i\+\+\], lookup_src\[0\]", "lookup_pair(lookup_src[lookup_i++], lookup_src[1]", file.read_text())
elif os.environ.get("CALL_FAULT") == "dynamic":
    text, count = re.subn(r"pair\(data\[i\+\+\], data\[(\d)\]", lambda m: "pair(data[i++], data[%d]" % (1 - int(m[1])), file.read_text())
elif os.environ.get("CALL_FAULT") == "snapshot":
    text, count = re.subn(r"\+ snapshot\[", "+ live[", file.read_text())
elif os.environ.get("CALL_FAULT") == "queue":
    text, count = re.subn(r"observed = q\[1\]", "observed = q[1] + 1", file.read_text())
elif os.environ.get("CALL_FAULT") == "row":
    text, count = re.subn(r"pair\(rows\[i\+\+\]", "pair(rows[i]", file.read_text())
elif os.environ.get("CALL_FAULT") == "insert":
    text, count = re.subn(r"q\.insert\(\d+, -1\)", "q.insert(0, -1)", file.read_text())
elif os.environ.get("CALL_FAULT") == "delete":
    text, count = re.subn(r"q\.delete\(1\)", "q.delete(q.size() - 1)", file.read_text())
elif os.environ.get("CALL_FAULT") == "wide":
    text, count = re.subn(r"a\[95:16\] = 80'h[0-9a-f]+;", "a[95:16] = 80'h0;", file.read_text())
elif os.environ.get("CALL_FAULT") == "replace":
    text, count = re.subn(r"original = '0;", "q[1] = '0;", file.read_text())
elif os.environ.get("CALL_FAULT") == "copy":
    text, count = re.subn(r"retired = '0;", "q[1] = '0;", file.read_text())
elif os.environ.get("CALL_FAULT") == "packed":
    text, count = re.subn(r"lookup_guard.value, lookup_guard.value,", "lookup_guard.value, lookup_other,", file.read_text())
elif os.environ.get("CALL_FAULT") == "numbered":
    text, count = re.subn(r"pair\(numbered\[i\+\+\]", "pair(numbered[i]", file.read_text())
elif os.environ.get("CALL_FAULT") == "named":
    text, count = re.subn(r'pair\(named\["k', 'pair(named["other', file.read_text())
elif os.environ.get("CALL_FAULT") == "wide-field":
    text, count = re.subn(r"packet\.value, packet\.value", "packet.value, words[0]", file.read_text())
elif os.environ.get("CALL_FAULT") == "array-field":
    text, count = re.subn(r"packets\[i\+\+\]", "packets[i]", file.read_text())
elif os.environ.get("CALL_FAULT") == "member":
    text, count = re.subn(r"lookup_guards\[lookup_i\+\+\]", "lookup_guards[lookup_i]", file.read_text())
elif os.environ.get("EXTRA_CALL") == "1":
    text, count = re.subn(r"lookup_counter = lookup_counter \+ 1", "lookup_counter = lookup_counter + 2", file.read_text())
elif os.environ.get("BAD_DEFAULT") == "1":
    text, count = re.subn(r"int sum = step \+ v", "int sum = step", file.read_text())
elif os.environ.get("BAD_SUPER") == "1":
    text, count = re.subn(r"super\.new\(v\)", "super.new(0)", file.read_text())
elif os.environ.get("DROP_CHILD") == "1":
    text, count = re.subn(r"lookup_link.child = lookup_leaf;", "", file.read_text())
else:
    text, count = re.subn(r"(localparam int lookup_int[^=]*= '\{'\{)-?\d+", r"\g<1>9999", file.read_text())
assert count == 1
file.write_text(text)
front = os.environ["REAL_VFE"]
cmd = [os.environ.get("DOTNET", "dotnet"), front] if front.endswith(".dll") else [front]
os.execvp(cmd[0], cmd + sys.argv[1:])
''')
    wrapper.chmod(0o755)
    env.update(REAL_VFE=env["VFE"], VFE=str(wrapper), DROP_CHILD="0", BAD_SUPER="0", BAD_DEFAULT="0", EXTRA_CALL="0", CALL_FAULT="")
    bad = run("compare", "42", "42", *options, status=1)
    assert "42 velosim lookup failed RULE lookup int" in bad and "got 9999 expected" in bad, bad
    assert "9999" in (root / "s42.sv").read_text()
    env["DROP_CHILD"] = "1"
    dropped = run("compare", "43", "43", *object_options, status=1)
    assert "43 velosim lookup failed RULE lookup object member" in dropped and "child:null" in dropped, dropped
    assert "lookup_link.child = lookup_leaf;" not in (root / "s43.sv").read_text()
    env.update(DROP_CHILD="0", BAD_SUPER="1")
    wrong = run("compare", "44", "44", *object_options, status=1)
    assert "44 velosim lookup failed RULE lookup inherited" in wrong and "value:'h0" in wrong, wrong
    assert "super.new(0)" in (root / "s44.sv").read_text()
    env.update(BAD_SUPER="0", BAD_DEFAULT="1")
    default = run("compare", "45", "45", *object_options, status=1)
    assert "45 velosim lookup failed RULE lookup inherited" in default and "checksum:" in default, default
    assert "int sum = step)" in (root / "s45.sv").read_text()
    env.update(BAD_DEFAULT="0", EXTRA_CALL="1")
    twice = run("compare", "46", "46", *object_options, status=1)
    assert "46 velosim lookup failed RULE lookup call count" in twice, twice
    assert "lookup_counter = lookup_counter + 2" in (root / "s46.sv").read_text()
    for seed, fault, label, changed in [("47", "function", "function count", "lookup_counter++; lookup_answer"),
                                        ("48", "method", "method result", "int y = x,"),
                                        ("49", "dispatch", "virtual base result", "function int score"),
                                        ("50", "binding", "virtual base result", "int b = a + 0"),
                                        ("51", "output", "task output", "dst = delta; acc = acc + delta;"),
                                        ("52", "inout", "task inout", "acc = delta;"),
                                        ("53", "task-count", "task count", "lookup_update(lookup_counter);"),
                                        ("54", "index", "task inout index", "lookup_j++]); lookup_j++;"),
                                        ("55", "alias", "task alias read", "lookup_alias(lookup_acc, lookup_other,"),
                                        ("71", "member", "task member count", "lookup_guards[lookup_i].value"),
                                        ("66", "packed", "task packed read", "lookup_guard.value, lookup_other,"),
                                        ("56", "ref", "task ref result", "lookup_pair(lookup_src[lookup_i++], lookup_src[1]")]:
        env.update(EXTRA_CALL="0", CALL_FAULT=fault)
        failed = run("compare", seed, seed, *object_options, status=1)
        assert f"{seed} velosim lookup failed RULE lookup {label}" in failed, failed
        saved = (root / f"s{seed}.sv").read_text()
        assert changed in saved
        if fault == "alias":
            assert saved.count(changed) == 2 and "lookup_alias(lookup_acc, lookup_acc," not in saved
        if fault == "dispatch":
            assert "virtual function int score" not in saved
        print(failed.strip())
    for seed, fault, label, changed in [
            ("57", "dynamic", "dynamic alias", "pair(data[i++], data["),
            ("58", "snapshot", "mixed arguments", "+ live["),
            ("59", "queue", "queue shift", "observed = q[1] + 1"),
            ("60", "row", "nested alias", "pair(rows[i]"),
            ("61", "insert", "queue insert", "q.insert(0, -1)"),
            ("62", "delete", "queue delete", "q.delete(q.size() - 1)"),
            ("63", "wide", "wide alias", "a[95:16] = 80'h0;"),
            ("64", "replace", "queue replacement", "q[1] = '0;"),
            ("69", "wide-field", "wide field", "packet.value, words[0]"),
            ("70", "array-field", "array field", "packets[i].value"),
            ("67", "numbered", "integer key", "pair(numbered[i],"),
            ("68", "named", "string key", 'pair(named["other'),
            ("65", "copy", "queue copy", "q[1] = '0;")]:
        env.update(CALL_FAULT=fault)
        failed = run("compare", seed, seed, *ref_options, status=1)
        assert f"{seed} velosim lookup failed RULE lookup {label}" in failed, failed
        saved = (root / f"s{seed}.sv").read_text()
        assert changed in saved and saved != run(seed, "--with", "array-refs")
        print(failed.strip())
    print(twice.strip(), default.strip(), wrong.strip(), good.strip(), four.strip(), live.strip(), both.strip(), bad.strip(), dropped.strip(), sep="\n")
