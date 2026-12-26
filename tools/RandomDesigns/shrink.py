#!/usr/bin/env python3
"""Shrinks a design from run.py while the difference stays. The result is in FILE with .min.sv at the end.

    shrink.py FILE [--against verilator] [--jobs 4] [--limit 100]

Run it again to go on from its last result. Candidates with missing drivers, open inputs, races or unset values are left out,
because two simulators may differ on those. Read the result with that in mind: the shorter design can still have a new reason to differ.
"""
import argparse, concurrent.futures, re, sys, tempfile, time
from pathlib import Path
import run, sim

WARNINGS = ("PINMISSING", "IMPLICIT", "MULTIDRIVEN", "UNDRIVEN", "SELRANGE")


def sound(src):
    """Every variable of a combinational block starts with an assignment to all of it, and no read comes before."""
    if any("return" not in f and " void " not in f for f in re.findall(r"^\s*function.*?endfunction", src, re.S | re.M)): return False
    for m in re.finditer(r"^  (always_comb|always @\(?\*\)?|always @\([^()]*\)) begin\n(.*?)^  end$", src, re.S | re.M):
        if m.group(1).startswith("always @(") and "edge" in m.group(1): continue
        ok = set()
        for l in m.group(2).split("\n"):
            t = re.match(r"^(\s*)([cx]\d+)(\S*) \S?= ", l) if not re.match(r"^\s*\{", l) else None
            if t and t.group(2) not in ok:
                n = t.group(2)
                if n[0] == "c" and re.search(rf"\b{n}\b", l[t.end():]): return False
                if n[0] == "c" and (t.group(3) or t.group(1) != "    "): return False
                ok.add(n)
            elif not t:
                for n in re.findall(r"^\s*\{(c\d+), (c\d+)\} = ", l):
                    if not set(n) <= ok: return False
    return True


def classify(src, partner, front=False):
    """The class of the first thing that goes wrong, "same", or None for a design that proves nothing. With front, only the front end runs."""
    if not sound(src): return None
    with tempfile.TemporaryDirectory(prefix="shrink_", dir=sim.WORK) as folder:
        (Path(folder) / "t.sv").write_text(src)
        code, out = sim.sh([sim.VERILATOR, "--lint-only", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", *(f"-Wwarn-{w}" for w in WARNINGS),
                            "--top-module", "t", "t.sv"], folder, 20)
        if code or re.search(rf"Warning-({'|'.join(WARNINGS)})", out): return None
        if front:
            failed = sim.elaborate(Path(folder))
            return f"velosim {failed[0]}" if failed else "same"
        for name, kind, detail in run.compare(Path(folder), [partner]):
            if kind == "same": continue
            # An x that appears only in the four-state model is another class than a wrong number.
            return f"{name} {kind}" + (" x" if partner == "four" and kind == "DIFFERENT" and "x" in detail.split(" for ")[0].lower().split(": ")[-1] else "")
        return "same"


def units(ls):
    """(first, last) of every line and every block."""
    out, st = [], []
    for i, l in enumerate(ls):
        cl = re.match(r"^\s*(end\b|endcase|endmodule|endfunction)", l)
        if cl:
            if st: s = st.pop(); out.append((s, i))
        if re.match(r"^\s*\);$|.*\)\);$", l) and st and ls[st[-1]].endswith(" ("): s = st.pop(); out.append((s, i)); continue
        op = l.endswith(" (") or re.search(r"\bbegin\b(\s*:\s*\w+)?\s*$", l) or re.match(r"^\s*(unique |priority )?case[zx]? ", l) or re.match(r"^(module|\s*function)\b", l)
        if op: st.append(i)
        elif not cl: out.append((i, i))
    return out


def without_lines(src):
    ls = src.split("\n")
    us = sorted(units(ls))
    cuts = []
    for s, e in us:
        cuts.append((e - s + 1, s, e, "block"))
        if e > s and not ls[s].endswith(" ("): cuts.append((2, s, e, "unwrap"))
    # Runs of neighbours at the top level of a module.
    top, last = [], -1
    for s, e in us:
        if s > last and re.match(r"  \S", ls[s]): top.append((s, e)); last = e
    for n in (32, 16, 8, 4):
        for i in range(0, len(top) - n + 1, n // 2): cuts.append((top[i+n-1][1] - top[i][0] + 1, top[i][0], top[i+n-1][1], "run"))
    for _, s, e, kind in sorted(cuts, key=lambda c: -c[0]):
        if kind == "unwrap": yield "\n".join(ls[:s] + ls[s+1:e] + ls[e+1:])
        elif kind == "block" or not any(re.match(r"(module|endmodule)", l) for l in ls[s:e+1]): yield "\n".join(ls[:s] + ls[e+1:])


def shorter_expressions(src):
    pairs, st = [], []
    for i, ch in enumerate(src):
        if ch in "({[": st.append(i)
        elif ch in ")}]" and st: s = st.pop(); pairs.append((s, i + 1))
    pairs.sort(key=lambda t: t[0] - t[1]); kids = {}
    for s, e in pairs:
        if src[s] == "[" : continue
        inner = [(x, y) for x, y in pairs if s < x and y < e and src[x] in "({"][:3]
        cast = re.search(r"(\d+'|\w+'|\$\w+|\w+)$", src[max(0, s-20):s])
        for x, y in inner: yield src[:s] + src[x:y] + src[e:]
        if cast: yield src[:s - len(cast.group())] + src[s:e] + src[e:]
        if e - s > 6:
            for v in ("0", "1") if src[s] == "(" else ("1'b0",): yield src[:s] + (f"({v})" if cast else v) + src[e:]
        body = src[s+1:e-1]
        # Each side of an operator, and each item of a list.
        dep = 0; cut = []
        for j, ch in enumerate(body):
            if ch in "({[": dep += 1
            elif ch in ")}]": dep -= 1
            elif dep == 0 and ch == ",": cut.append((j, j + 1))
            elif dep == 0 and ch == " " and re.match(r" (\S{1,3}|inside) ", body[j:]) and not re.match(r" (\w)", body[j:]): cut.append((j, j + len(re.match(r" \S+ ", body[j:]).group())))
        for x, y in cut:
            if "," in body[x:y]: yield src[:s+1] + body[:x] + src[e-1:]; yield src[:s+1] + body[y:].lstrip() + src[e-1:]
            else: yield src[:s] + "(" + body[:x] + ")" + src[e:]; yield src[:s] + "(" + body[y:] + ")" + src[e:]
        parts = [0] + [y for x, y in cut if "," in body[x:y]] + [len(body) + 1]
        if len(parts) > 3:
            for u, v in zip(parts, parts[1:]): yield src[:s+1] + (body[:u] + body[v:]).strip().rstrip(",") + src[e-1:]


def smaller_names(src):
    for m in re.finditer(r"\[(\d+):0\]", src):
        n = int(m.group(1))
        for k in (7, 0):
            if n > k: yield src[:m.start()] + f"[{k}:0]" + src[m.end():]
    for m in re.finditer(r"\b[a-z]+\d+\b(\[[^\[\]]*\])*", src):
        yield src[:m.start()] + "0" + src[m.end():]


def climb(src, candidates, test, jobs, end, save):
    """Takes every candidate that still fails, several at a time."""
    todo, skipped = iter(list(candidates(src))), 0
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        while time.time() < end:
            batch = [c for _, c in zip(range(jobs * 2), todo)]
            if not batch: break
            fails = list(pool.map(lambda c: len(c) < len(src) and test(c), batch))
            if any(fails):
                src = batch[fails.index(True)]
                save(src)
                todo = iter(list(candidates(src))[skipped:])
            else: skipped += len(batch)
    return src


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("file", type=Path); p.add_argument("--against", default="verilator", choices=["verilator", "verilator-O0", "icarus", *run.MODELS])
    p.add_argument("--jobs", type=int, default=4); p.add_argument("--limit", type=int, default=100, help="seconds")
    a = p.parse_args()
    sim.WORK.mkdir(parents=True, exist_ok=True)
    out = a.file.with_suffix(".min.sv")
    src = (out if out.exists() else a.file).read_text()
    # Parentheses let the shrinker drop terms of the checksum.
    src = re.sub(r"assign (oh?\d*) = ([^(].*\^.*);", r"assign \1 = (\2);", src)
    want = classify(src, a.against)
    print("class:", want, flush=True)
    if want in (None, "same"): sys.exit("nothing to shrink")
    end, size = time.time() + a.limit, 0
    while time.time() < end and size != len(src):
        size = len(src)
        for candidates in (without_lines, shorter_expressions, smaller_names):
            src = climb(src, candidates, lambda c: classify(c, a.against, want.startswith("velosim front end")) == want, a.jobs, end, out.write_text)
            print(candidates.__name__, len(src), "bytes", src.count("\n"), "lines", flush=True)
    out.write_text(src)
    print(src)


if __name__ == "__main__": main()
