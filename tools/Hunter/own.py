#!/usr/bin/env python3
"""Makes one file out of each testbench of a repository, for Hunter: its modules, packages and included files, with a top module t.

    own.py REPOSITORY OUT [--skip REGEX]

A testbench is a module without ports in a file that calls $finish. Reads the repository only. Prints what each one lacks.
"""
import argparse, re
from pathlib import Path

HDL = {".v", ".sv", ".vh", ".svh"}


def bare(text): return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', " ", text, flags=re.S)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("repository", type=Path); p.add_argument("out", type=Path); p.add_argument("--skip", default="(?!)")
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    files = {f: f.read_text(errors="replace") for f in sorted(a.repository.rglob("*")) if f.suffix in HDL and f.is_file() and ".git" not in f.parts and not re.search(a.skip, f.relative_to(a.repository).as_posix())}
    clean = {f: bare(t) for f, t in files.items()}
    home = {}   # the files that define a name
    for f, t in clean.items():
        if f.suffix in (".vh", ".svh"): continue
        for m in re.finditer(r"^\s*(?:module|package|interface|program)\s+(?:automatic\s+|static\s+)?(\w+)", t, re.M): home.setdefault(m[1], []).append(f)
    known = set(home)

    def near(name, f, among):   # the one whose path shares most with this file's
        return max(among, key=lambda g: (g == f, g.parent == f.parent, len([1 for x, y in zip(g.parts, f.parts) if x == y]), "rtl" in g.parts))

    def includes(f, text, missing, seen=()):
        def one(m):
            found = [g for g in files if g.name == Path(m[1]).name and g.as_posix().endswith(m[1].lstrip("./"))]
            if not found or m[1] in seen: missing.add("file " + m[1]); return ""
            g = near(m[1], f, found)
            return includes(g, files[g], missing, (*seen, m[1]))
        return re.sub(r'^[ \t]*`include\s+"([^"]+)"[^\n]*', one, text, flags=re.M)

    for f, t in clean.items():
        if "$finish" not in t and "$fatal" not in t: continue
        if f.suffix in (".vh", ".svh"): continue
        tops = [m[1] for m in re.finditer(r"^\s*module\s+(\w+)([^;]*);", t, re.M) if not re.search(r"\b(input|output|inout)\b", m[2]) and re.fullmatch(r"\s*(#\s*\(.*\))?\s*(\(\s*\))?\s*", m[2], re.S)]
        for top in tops:
            if len(home[top]) > 1 and any(re.search(rf"\b{top}\s+(?:#|\w+\s*\()", x) for g, x in clean.items() if g == f): continue
            order, missing, state = [], set(), {}

            def visit(g):
                if g in state: return
                state[g] = 1
                text = includes(g, files[g], missing)
                b = bare(text)
                used = re.findall(r"\b([A-Za-z_]\w*)\s*(?:#\s*\(|::|\.\s*\w+\s+\w+\s*[,)]|\s\w+\s*(?:\[[^\]]*\]\s*)?\()", b)   # instances, packages and interface ports
                for name in sorted(set(used) & known):
                    if g not in home[name]: visit(near(name, g, home[name]))
                for m in re.finditer(r"^\s*(?!(?:module|else|begin|end|if|case|return|assign|function|task|class|typedef|package|interface)\b)([A-Za-z_]\w*)\s+(?:#\s*\(.*?\)\s*)?[A-Za-z_]\w*\s*\(\s*\.", b, re.M | re.S):
                    if m[1] not in known: missing.add("module " + m[1])

                def data(m):   # memory files are named from the place where the author runs it
                    found = [d for d in a.repository.rglob(Path(m[2]).name) if d.is_file()]
                    if not found: missing.add("file " + m[2]); return m[0]
                    return f'{m[1]}"{near("", g, found)}"'
                order.append((g, re.sub(r'(\$readmem[hb]\s*\(\s*)"([^"]+)"', data, text)))
            visit(f)
            name = re.sub(r"\W+", "_", f"{a.repository.name}_{f.relative_to(a.repository).with_suffix('').as_posix()}") + ("" if len(tops) == 1 else "_" + top)
            text = "".join(f"`resetall\n`timescale 1ns/1ps\n// {g.relative_to(a.repository).as_posix()}\n{x}\n" for g, x in order)
            (a.out / f"{name}.sv").write_text(text + f"module t; {top} own(); endmodule\n")
            print(name, len(order), "files", text.count("\n"), "lines", "; ".join(sorted(missing)))


main()
