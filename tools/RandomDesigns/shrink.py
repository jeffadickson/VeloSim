#!/usr/bin/env python3
"""Shrinks a design from run.py while the difference stays. The result is in FILE with .min.sv at the end.

    shrink.py FILE [--against verilator] [--jobs 4] [--limit 100]

First it looks for the one term of the outputs that differs, and keeps only what that term depends on. Then it cuts ports, blocks,
lines and expressions. Cuts are edits of the text, so those that work are taken together.

Run it again to go on from its last result. Candidates with missing drivers, open inputs, races or unset values are left out,
because two simulators may differ on those. Read the result with that in mind: the shorter design can still have a new reason to differ.
"""
import argparse, concurrent.futures, re, sys, tempfile, time
from pathlib import Path
import run, sim

WARNINGS = ("PINMISSING", "IMPLICIT", "MULTIDRIVEN", "UNDRIVEN", "SELRANGE")


def sound(src):
    """Every variable of a combinational block starts with an assignment to all of it, and no read comes before."""
    if any("return" not in f and not re.search(r"\bvoid\b|\bnew\b *[(;]", f.split("\n")[0]) for f in re.findall(r"^\s*function.*?endfunction", src, re.S | re.M)): return False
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


def lint(folder):
    """The exit code of Verilator, and which of WARNINGS it gives for t.sv."""
    code, out = sim.sh([sim.VERILATOR, "--lint-only", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", *(f"-Wwarn-{w}" for w in WARNINGS),
                        "--top-module", "t", "t.sv"], folder, 20)
    return code, set(re.findall(r"Warning-(\w+)", out)) & set(WARNINGS)


SIGNAL = '"RP SIG %m %0t %h"'   # printed by a design that is cut down to one wrong signal


def classify(src, partner, front=False, strict=True, usual=()):
    """The class of the first thing that goes wrong, "same", or None for a design that proves nothing. With front, only the front end runs.
    usual: warnings that the first design has too, which then say nothing.
    Not strict: the design need only be legal, because the fault is a refusal or a crash and no difference that two simulators may have."""
    if strict and not sound(src): return None
    with tempfile.TemporaryDirectory(prefix="shrink_", dir=sim.WORK) as folder:
        (Path(folder) / "t.sv").write_text(src)
        code, warnings = lint(folder)
        if code or strict and warnings - set(usual): return None
        if front:
            failed = sim.elaborate(Path(folder))
            return f"velosim {failed[0]}" if failed else "same"
        for name, kind, detail in run.compare(Path(folder), [partner]):
            if kind == "same": continue
            # A process that never ran leaves a 0, which is another fault than a wrong number. Small designs slip from one to the other easily.
            values = re.search(r"(\w+) for (\w+)", detail) if strict and SIGNAL in src else None
            zeros = "".join(" 0" if not v.strip("0") else " 1" for v in values.groups()) if values else ""
            # An x that appears only in the four-state model is another class than a wrong number.
            return f"{name} {kind}" + (" x" if partner == "four" and kind == "DIFFERENT" and "x" in detail.split(" for ")[0].lower().split(": ")[-1] else "") + zeros
        return "same"


# ---- cuts: lists of (first, last, new text), as positions in the source
def apply(src, edits):
    for s, e, new in sorted(edits, reverse=True): src = src[:s] + new + src[e:]
    return src


def places(ls):
    """Where each line starts, and the end."""
    at = [0]
    for l in ls: at.append(at[-1] + len(l) + 1)
    return at


def units(ls):
    """(first, last) of every line and every block."""
    out, st = [], []
    for i, l in enumerate(ls):
        cl = re.match(r"^\s*(end\b|endcase|endmodule|endfunction|endtask|endinterface|endpackage|endproperty|join)", l)
        if cl:
            if st: s = st.pop(); out.append((s, i))
        if re.match(r"^\s*\);$|.*\)\);$", l) and st and ls[st[-1]].endswith(" ("): s = st.pop(); out.append((s, i)); continue
        op = l.endswith(" (") or re.search(r"\bbegin\b(\s*:\s*\w+)?\s*$", l) or re.match(r"^\s*(unique |priority )?case[zx]? ", l) or re.match(r"^(module|interface|package|\s*function|\s*task|\s*property|\s*fork)\b", l) and not re.search(r"\bend\w*$", l)
        if re.search(r"\bend(case|function|task|property)?$", l) and not cl: op = False
        if op: st.append(i)
        elif not cl: out.append((i, i))
    return out


class Module:
    """A module or interface of the source, with the parts between its ports and its end."""
    def __init__(m, ls, first, last, us):
        m.first, m.last = first, last; m.name = re.match(r"(?:module|interface) (\w+)", ls[first]).group(1)
        k = first
        while not ls[k].rstrip().endswith(";"): k += 1
        m.head = k; m.parts, end = [], k
        m.outs = {n: bool(d) for n, d in re.findall(r"\boutput .*?(\w+)((?: \[[^\]]*\])*)(?=, *(?:in|out)put|,$|\);)", "\n".join(ls[first:k + 1]), re.M)}   # and whether they are unpacked
        for s, e in us:
            if s > end and e < last: m.parts.append((s, e)); end = e


def modules(ls):
    us = sorted(units(ls), key=lambda u: (u[0], -u[1]))
    return [Module(ls, s, e, us) for s, e in us if re.match(r"(module|interface) ", ls[s])]


WORD = re.compile(r"[A-Za-z_]\w*")
PROCESS = re.compile(r"\s*(always|initial|final|assign|assert|cover|property|if|for|\w+: (assert|cover)|function|task|end|\$)")


def flat(text, pairs="()[]{}"):
    """The text without what is in brackets."""
    out, depth = [], 0
    for ch in text:
        if ch in pairs[::2]: depth += 1
        elif ch in pairs[1::2]: depth -= 1
        elif not depth: out.append(ch)
    return "".join(out)


def words(text):
    """The names in a text, without numbers, fields of structures, system functions and what a block or function declares for itself."""
    ls = text.split("\n"); own = set()
    for i, l in enumerate(ls):
        if i == 0 and re.match(r"\s*(function|task)", l): own.update(re.findall(r"(\w+)(?: ?\[[^\]]*\])*(?=, |\);)", l))
        elif i or len(ls) > 1: own.update(re.findall(r"^\s+(?:static |automatic )?(?!return|else|end|begin|if|case|disable|assign|assert)[a-z][\w:]*(?: signed| unsigned)?(?: ?\[[^\]]*\])* (\w+)(?: ?\[[^\]]*\])*(?: =[^=]|;|,)", l) if i else [])
        if i or "for" in l: own.update(re.findall(r"\b(?:int|genvar) (\w+)", l))
    return {w for w in WORD.findall(re.sub(r"\d*'s?[bodh][0-9a-fA-FxXzZ?_]+|\$(?!root)\w+|\"[^\"]*\"|(?<=\.)[fm]\d+\b|\b[fm]\d+:|\.(?:hi|lo)\b|\b(?:hi|lo):", " ", text)) if w not in own}


def written(text, names): return places_written(text, names) & words(text)


def places_written(text, names):
    """The names that this part of a module declares or may write. names: the modules by name."""
    first = WORD.search(text); port = "|".join(["p", *{o for m in names.values() for o in m.outs}])
    def given():
        out = set()
        for m in re.finditer(rf"\.(?:{port})\(", text):
            depth, k = 1, m.end()
            while depth and k < len(text): depth += {"(": 1, ")": -1}.get(text[k], 0); k += 1
            out.update(WORD.findall(text[m.end():k]))
        return out
    if not first: return set()
    if first.group() in names and re.match(r"\s*\w+( #\(.*?\))? \w+.*?\(", text):   # an instance, with outputs called o... and ports called p
        inst = re.match(r"\s*\w+(?: #\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\))? (\w+)", text)
        out = ({inst.group(1)} if inst else set()) | given()
        return out
    f = flat(text)
    if not PROCESS.match(text): return set(re.findall(r"(\w+)\s*(?:=|,|;)", f))
    out = set(re.findall(r"\b(?:function|task)\b[^;]*?(\w+)\s*;", f)) | set(re.findall(r"^\s*property (\w+)", text))
    if first.group() in ("for", "if"): out |= given()   # instances in a loop
    for n in re.findall(r"([\w.$]+)\s*(?:<=|[-+^|&]?=(?!=)|\+\+|--)", f) + re.findall(r"(?:->|force|release)\s*([\w.$]+)", f): out.update(n.split("."))
    for l in re.findall(r"\{([^={}]*)\}\s*<?=(?!=)", text): out.update(WORD.findall(l))
    for l in re.findall(r"^\s*(?:\w+: |else |begin )*((?:[a-z_]\w*[.:]*)+\(.*\));", text, re.M):   # a call may write its arguments
        if not re.match(r"(if|for|foreach|while|repeat|wait|case|assert|assign)\b", l): out.update(WORD.findall(l))
    return out


def prune(ls, change=None, prints=False):
    """Deletes what the outputs of the module at the top don't depend on. change: a line and its new text. prints: keep what prints."""
    if change: ls = ls[:change[0]] + [change[1]] + ls[change[0] + 1:]
    ms = modules(ls); names = {m.name: m for m in ms}; top = ms[-1]
    parts = [(m, s, e, "\n".join(ls[s:e+1])) for m in ms if m is not top for s, e in m.parts]
    does = [written(x[3], names) for x in parts]; inst = {w for x, d in zip(parts, does) for w in [WORD.search(x[3])] if w and w.group() in names for w in [re.search(r"(\w+)( \[[^\]]*\])? \(", x[3])] if w and d for w in [w.group(1)]}
    need, live, keep = set(), {top.name}, set()
    for m in ms:
        if m is top: need.update(words("\n".join(ls[m.first:m.last]))); live.update(need & set(names))
    wanted = {m.name for m, _, _, text in parts if '"RP SIG' in text}   # modules with a signal that must stay, and those with an instance of one
    for _ in ms: wanted |= {m.name for m, _, _, text in parts for w in [WORD.search(text)] if w and w.group() in wanted}
    grew = True
    while grew:
        grew = False
        for i, (m, s, e, text) in enumerate(parts):
            if i in keep or m.name not in live: continue
            out = re.match(r"\s*assign (p\.)?o\w*\b", text)
            hit = does[i] & need - (inst if PROCESS.match(text) else set())
            if out or hit or '"RP SIG' in text or not PROCESS.match(text) and WORD.search(text) and WORD.search(text).group() in wanted or re.match(r"\s*(modport|typedef|import)\b", text) or prints and "$" in text and re.search(r"\$(display|write|error|warning|info|strobe|monitor|finish|fatal)", text):
                keep.add(i); grew = True; w = words(text); need.update(w); live.update(set(w) & set(names))
        for m in ms:
            if m.name in live:
                w = words(" ".join(ls[m.first:m.head + 1]))
                if not w <= need: need |= w; live |= w & set(names); grew = True
    drop = [(s, e) for i, (m, s, e, _) in enumerate(parts) if i not in keep and m.name in live] + [(m.first, m.last) for m in ms if m.name not in live]
    at = places(ls); return [(at[s], at[e + 1], "") for s, e in drop]


def terms(text):
    """The sides of the operators at the top level of an expression in brackets or not."""
    text = text.strip()
    while text.startswith("(") and text.endswith(")") and "" == flat(text): text = text[1:-1].strip()
    out, depth, last = [], 0, 0
    for i, ch in enumerate(text):
        depth += (ch in "({[") - (ch in ")}]")
        if not depth and text.startswith(" ^ ", i): out.append(text[last:i]); last = i + 3
    return out + [text[last:]]


def cones(src):
    """Only what one output, or one term of an output, or a block that prints depends on. The smallest first."""
    yield from sorted(all_cones(src), key=lambda c: len(c[0][2]))


def all_cones(src):
    ls = src.split("\n"); at = places(ls)
    outs = [(i, m) for i, l in enumerate(ls) for m in [re.match(r"(\s*assign (?:p\.)?o\w* = )(.*);$", l)] if m]
    def only(changes, **more):
        new = list(ls)
        for i, t in changes.items(): new[i] = t
        return [(0, len(src), apply("\n".join(new), prune(new, **more)))]
    yield only({}); yield only({}, prints=True)   # as it is
    ms = modules(ls)
    for m in reversed(ms):
        mine = [(i, o) for i, o in outs if m.first < i < m.last]; zero = {i: o.group(1) + ("'{default:'0};" if m.outs.get(WORD.findall(o.group(1))[-1]) else "'0;") for i, o in mine if o.group(2) not in ("'0", "'{default:'0}")}
        yield only(zero, prints=True); yield only(zero)
        for i, o in mine:
            if i not in zero: continue
            parts = terms(o.group(2))
            for t in parts if len(parts) > 1 else [o.group(2)]: yield only({**zero, i: f"{o.group(1)}({t});"})
            if len(mine) > 1: yield only({i: zero[i]})


def first_wrong(src, partner):
    """Cuts that print one signal and keep only what it depends on: the signals that differ first. One run prints all of them."""
    ls = src.split("\n"); ms = modules(ls); new = list(ls); unpacked = set(re.findall(r"^\s*typedef struct \{.*\} (\w+);", src, re.M)); names = {}
    kind = r"(?:logic|bit|int|byte|shortint|longint|integer|\w+_t)\b(?: signed| unsigned)?(?: ?\[[^\]]*\])*"
    for m in ms[:-1]:
        head = " ".join(ls[m.first:m.head + 1]); found = re.findall(rf"\b(?:in|out)put ({kind}) (\w+)(?=,|\);)", head)
        for s, e in m.parts: found += re.findall(rf"^  ({kind}) (\w+)(?= =|;|,)", ls[s]) if s == e else []
        names[m.name] = [n for t, n in found if t.split()[0].split("[")[0] not in unpacked]
        if names[m.name]: new[m.last] = "  always @(t.clk) begin #3;\n" + "".join(f'    $display("SIG {m.name}.{n} %m %0t %h", $time, {n});\n' for n in names[m.name]) + "  end\n" + ls[m.last]
    with tempfile.TemporaryDirectory(prefix="shrink_", dir=sim.WORK) as folder:
        folder = Path(folder); (folder / "t.sv").write_text("\n".join(new)); four = partner == "four"
        if sim.elaborate(folder): return
        a = sim.velosim(folder, outside_clock=four)
        b = sim.verilator(folder, *(["-O0"] if partner == "verilator-O0" else [])) if partner.startswith("verilator") else sim.icarus(folder) if partner == "icarus" else \
            sim.velosim(folder, partner, *run.MODELS[partner], outside_clock=four)
    if a[0] != "ok" or b[0] != "ok": return
    values = lambda text: {tuple(w[1:4]): w[4] for w in (l.split() for l in text.split("\n")) if len(w) == 5 and w[0] == "SIG"}
    a, b = values(a[1]), values(b[1]); first = {}
    for (n, where, time), v in a.items():
        if (n, where, time) in b and b[n, where, time] != v: first[n] = min(first.get(n, 1 << 60), int(time))
    seen = {n: next((a[k], b[k]) for k in a if k[0] == n and int(k[2]) == t and k in b and a[k] != b[k]) for n, t in first.items()}
    print("first wrong:", "; ".join(f"{n} at {t} ({seen[n][0]} for {seen[n][1]})" for n, t in sorted(first.items(), key=lambda x: x[1])[:5]), flush=True)
    out = []
    for name, _ in sorted(first.items(), key=lambda x: x[1])[:40]:
      m, n = name.split("."); m = next(x for x in ms if x.name == m)
      for zeros in (ms[:-1], ms[-2:-1]):   # the other outputs as 0: of all modules, or only of the design, because the signal may depend on them
        new = list(ls)
        for k in zeros:
            for i in range(k.first, k.last):
                o = re.match(r"(\s*assign (?:p\.)?(o\w*) = ).*;$", ls[i])
                if o and (k is not m or o.group(2) != n): new[i] = o.group(1) + ("'{default:'0};" if k.outs.get(o.group(2)) else "'0;")
        new[m.last] = f'  always @(t.clk) #3 $display("RP SIG %m %0t %h", $time, {n});\n' + ls[m.last]; new = "\n".join(new).split("\n")
        out.append([(0, len(src), apply("\n".join(new), prune(new)))])
    yield from sorted(out, key=lambda c: len(c[0][2]))


def without_ports(src):
    """A port less: an input becomes a constant, and an output a variable that nothing reads."""
    ls = src.split("\n"); at = places(ls); ms = modules(ls)
    for m in ms[:-1]:
        head = "\n".join(ls[m.first:m.head + 1]); ports = head[head.rfind(") (") + 3:] if ") (" in head else ""
        start = at[m.first] + len(head) - len(ports); k = 0
        for p in re.split(r",\s*(?=(?:input|output) )", ports):
            s = ports.index(p, k); k = s + len(p); q = re.match(r"(input|output) (.*?)(\w+)((?: \[[^\]]*\])*)\s*(\);)?$", p, re.S)
            if not q or len(re.findall(r"\b(?:in|out)put\b", ports)) < 2: continue
            how, t, name, dims, last = q.groups(); value = "'{default:'0}" if dims else "'0"
            a, b = (s - (len(ports[:s]) - len(ports[:s].rstrip(", \n"))), k - len(last or "")) if last else (s, s + len(p) + re.match(r",?\s*", ports[s + len(p):]).end())
            edits = [(start + a, start + b, ""), (at[m.head + 1], at[m.head + 1], f"  {t.replace('logic ', 'logic ')}{name}{dims}{f' = {value}' if how == 'input' else ''};\n")]
            for c in re.finditer(rf"^  {m.name}\b[^;]*;$", src, re.M):
                for x in re.finditer(rf"\.{name}\(", c.group()):
                    depth, e = 1, x.end()
                    while depth: depth += {"(": 1, ")": -1}.get(c.group()[e], 0); e += 1
                    i = c.start() + x.start(); j = c.start() + e; after = re.match(r",\s*", src[j:])
                    if after: j += after.end()
                    else: i -= len(src[:i]) - len(re.sub(r",\s*$", "", src[:i]))
                    edits.append((i, j, ""))
            yield edits


def without_lines(src):
    ls = src.split("\n"); at = places(ls); us = sorted(units(ls)); cuts = []; ms = modules(ls); names = {m.name: m for m in ms}
    line = lambda s, e: (at[s], min(at[e + 1], len(src)), "")
    # A variable without a first value, which gets one when what drives it goes.
    bare = {m.group(2): (at[i] + len(m.group(1)), bool(m.group(3))) for i, l in enumerate(ls) for m in [re.match(r"(  (?!wire|event|assign|import|typedef|return)[a-z][\w:]*(?: signed| unsigned)?(?: ?\[[^\]]*\])* (\w+)((?: \[[^\]]*\])*));$", l)] if m}
    for s, e in us:
        text = "\n".join(ls[s:e+1]); edits = [line(s, e)]; cuts.append((e - s + 1, edits))
        if re.match(r"  \S", ls[s]):
            first = [(bare[n][0], bare[n][0], " = '{default:'0}" if bare[n][1] else " = '0") for n in sorted(written(text, names)) if n in bare and not at[s] <= bare[n][0] < at[e + 1]]
            if first: cuts.append((e - s + 1.5, edits + first))
        if e > s and not ls[s].endswith(" ("): cuts.append((2, [line(s, s), line(e, e)]))
    # Runs of neighbours, at the top level of a module and inside of blocks.
    groups, st = {}, []
    for s, e in sorted(us, key=lambda u: (u[0], -u[1])):
        while st and st[-1] < s: st.pop()
        if not re.match(r"\S", ls[s]): groups.setdefault((len(st), st[-1] if st else 0), []).append((s, e))
        if e > s: st.append(e)
    for g in groups.values():
        for n in (32, 16, 8, 4, 2):
            for i in range(0, len(g) - n + 1, max(1, n // 2)): cuts.append((g[i+n-1][1] - g[i][0] + 1, [line(g[i][0], g[i+n-1][1])]))
    for s, e in us:   # a function that only returns 0
        if e - s > 1 and re.match(r"\s*function (?!automatic void|void)", ls[s]) and ls[s].endswith(";"): cuts.append((e - s, [(at[s + 1], at[e], "    return 0;\n")]))
    yield from (c for _, c in sorted(cuts, key=lambda c: -c[0]))


def shorter_expressions(src):
    pairs, st = [], []
    for i, ch in enumerate(src):
        if ch in "({[": st.append(i)
        elif ch in ")}]" and st: s = st.pop(); pairs.append((s, i + 1))
    pairs.sort(key=lambda t: t[0] - t[1])
    for m in re.finditer(r"(?<= = )(?!'0;|0;)[^;\n]{3,}(?=;)", src): yield [(m.start(), m.end(), "0")]; yield [(m.start(), m.end(), "'0")]
    for s, e in pairs:
        if src[s] == "[" : continue
        inner = [(x, y) for x, y in pairs if s < x and y < e and src[x] in "({"][:3]
        cast = re.search(r"(\d+'|\w+'|\$\w+|\w+)$", src[max(0, s-20):s])
        for x, y in inner: yield [(s, x, ""), (y, e, "")]
        if cast: yield [(s - len(cast.group()), s, "")]
        if e - s > 3:
            for v in ("0", "1") if src[s] == "(" else ("1'b0",): yield [(s, e, f"({v})" if cast else v)]
            if cast: yield [(s - len(cast.group()), e, "0")]
        body = src[s+1:e-1]
        # Each side of an operator, and each item of a list.
        dep = 0; cut = []
        for j, ch in enumerate(body):
            if ch in "({[": dep += 1
            elif ch in ")}]": dep -= 1
            elif dep == 0 and ch == ",": cut.append((j, j + 1))
            elif dep == 0 and ch == " " and re.match(r" (\S{1,3}|inside) ", body[j:]) and not re.match(r" (\w)", body[j:]): cut.append((j, j + len(re.match(r" \S+ ", body[j:]).group())))
        for x, y in cut: yield [(s + 1 + x, e - 1, "")]; yield [(s + 1, s + 1 + y, "")]
        parts = [0] + [y for x, y in cut if "," in body[x:y]] + [len(body) + 1]
        if len(parts) > 3:
            for u, v in zip(parts, parts[1:-1]): yield [(s + 1 + u, s + 1 + v, "")]
            yield [(s + parts[-2], e - 1, "")]


def smaller_names(src):
    for m in re.finditer(r"\[(\d+):0\]", src):
        n = int(m.group(1))
        for k in (7, 0):
            if n > k: yield [(m.start(), m.end(), f"[{k}:0]")]
    for m in re.finditer(r"\b[a-z]+\d+\b(\[[^\[\]]*\])*", src): yield [(m.start(), m.end(), "0")]


def climb(src, candidates, test, jobs, end, save, tried):
    """Takes every cut that still fails. Several are tried at a time, and those that work are taken together if that works too."""
    todo, skipped = iter(list(candidates(src))), 0
    def fails(new):
        if len(new) >= len(src) or hash(new) in tried: return False
        ok = test(new)
        if not ok: tried.add(hash(new))
        return ok
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        while time.time() < end:
            batch = [c for _, c in zip(range(jobs * 2), todo)]
            if not batch: break
            good = [c for c, ok in zip(batch, pool.map(lambda c: fails(apply(src, c)), batch)) if ok]
            if not good: skipped += len(batch); continue
            good.sort(key=lambda c: len(apply(src, c)))
            both = list(good[0])
            for c in good[1:]:
                if all(e <= x or y <= s for s, e, _ in c for x, y, _ in both): both += c
            tries = [both, good[0]] if len(both) > len(good[0]) else [both]
            src = next(new for new in (apply(src, c) for c in tries) if new == apply(src, good[0]) or fails(new))
            save(src)
            todo = iter(list(candidates(src))[skipped:])
    return src


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("file", type=Path); p.add_argument("--against", default="verilator", choices=["verilator", "verilator-O0", "icarus", *run.MODELS])
    p.add_argument("--jobs", type=int, default=4); p.add_argument("--limit", type=int, default=100, help="seconds"); p.add_argument("--class", action="store_true", help="only print what goes wrong", dest="only_class")
    a = p.parse_args()
    sim.WORK.mkdir(parents=True, exist_ok=True)
    out = a.file.with_suffix(".min.sv")
    src = (out if out.exists() else a.file).read_text()
    with tempfile.TemporaryDirectory(prefix="shrink_", dir=sim.WORK) as folder:
        (Path(folder) / "t.sv").write_text(src); usual = lint(folder)[1]
    want = classify(src, a.against, usual=usual)
    if want is None:   # a refusal or a crash is a fault in any legal design
        want = classify(src, a.against, strict=False, usual=usual)
        if want and "DIFFERENT" in want: want = None
    if a.only_class: print(want); return
    print("class:", want, src.count("\n"), "lines", flush=True)
    if want in (None, "same"): sys.exit("nothing to shrink")
    sim.RUN_SECONDS = 5   # these designs take far less than a second, and a cut can make one that never ends
    begun, size, tried = time.time(), 0, set(); end = begun + a.limit
    front = want.startswith("velosim front end"); strict = "DIFFERENT" in want
    def same(new):   # the print of the wrong signal has to stay as it is
        return (SIGNAL not in src or SIGNAL in new) and (classify(new, a.against, front, strict, usual) or "").startswith(want)
    while time.time() < end and size != len(src):
        size = len(src)
        look = lambda s: first_wrong(s, a.against) if strict and '"RP SIG' not in s else ()
        for candidates in (look, cones, without_lines, without_ports, shorter_expressions, smaller_names):
            src = climb(src, candidates, same, a.jobs, end, out.write_text, tried)
            if strict and SIGNAL in src and candidates in (look, all_cones, cones): want = classify(src, a.against, front, strict, usual) or want
            print(f"{time.time() - begun:.0f} s", candidates.__name__.replace("<lambda>", "first_wrong"), len(src), "bytes", src.count("\n"), "lines", len(tried), "useless cuts", flush=True)
    out.write_text(src)
    if strict: list(first_wrong(src, a.against))   # prints its signals
    print(src)


if __name__ == "__main__": main()
