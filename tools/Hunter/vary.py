#!/usr/bin/env python3
"""Prints a variation of a small design, to look for faults near a known one.

    vary.py FILE SEED

Changes one to four things: a width, a sign, an operator, a constant, a clock edge, or what surrounds an expression. The same
file and seed always give the same variation. It may be illegal or prove nothing, so hunter.cpp lets Verilator check it first.
"""
import random, re, sys

OPERATORS = [["+", "-", "^", "|", "&"], ["<", ">", "<=", ">=", "==", "!="], ["<<", ">>", ">>>"], ["&&", "||"]]


def width(r, s):
    m = r.choice(list(re.finditer(r"\b(logic|bit|reg)( signed)? \[(\d+):0\]", s)))
    n = r.choice([0, 6, 7, 8, 14, 15, 16, 30, 31, 32, 33, 62, 63, 64, 65, 94, 95, 96, 127, 128, int(m[3]) + 1, max(int(m[3]) - 1, 0)])
    return s[:m.start(3)] + str(n) + s[m.end(3):]


def sign(r, s):
    m = r.choice(list(re.finditer(r"\b(logic|bit|reg)( signed)?(?= [\[a-z])", s)))
    return s[:m.start()] + m[1] + ("" if m[2] else " signed") + s[m.end():]


def operator(r, s):
    m = r.choice([m for m in re.finditer(r"(?<=[\w)\]}]) (\S{1,3}) (?=[\w({~!&|^$-])", s) if any(m[1] in g for g in OPERATORS)
                  and not (m[1] == "<=" and re.search(r"(^|;|begin|\)|else)\s*[\w.\[\]:]+$", s[max(0, m.start() - 60):m.start()]))])   # not an assignment
    return s[:m.start(1)] + r.choice([o for g in OPERATORS if m[1] in g for o in g if o != m[1]]) + s[m.end(1):]


def constant(r, s):
    m = r.choice(list(re.finditer(r"\b(\d+)'(s?)([hd])([0-9a-f]+)\b", s)))
    w = int(m[1]); v = r.choice([0, 1, (1 << w) - 1, 1 << (w - 1), (1 << (w - 1)) - 1, r.getrandbits(w)])
    return s[:m.start()] + f"{w}'{r.choice(['s', ''])}h{v:x}" + s[m.end():]


def edge(r, s):
    m = r.choice(list(re.finditer(r"\b(pos|neg)edge (?=clk)", s)))
    return s[:m.start()] + ("neg" if m[1] == "pos" else "pos") + "edge " + s[m.end():]


def around(r, s):
    """Puts something around the right side of an assignment."""
    m = r.choice(list(re.finditer(r"(?<![<>=!])(?: = | <= )([^;'\"]*[\w)\]}]);", re.sub(r"\bfor \([^)]*\)|\bparameter [^;]*;|\blocalparam [^;]*;", lambda x: "?" * len(x[0]), s))))
    if "?" in m[1] or m[1].strip().startswith("new"): raise IndexError
    e = m[1]
    new = r.choice([f"$signed({e})", f"$unsigned({e})", f"{{{e}}}", f"(({e}) + 1'b1)", f"(({e}) >>> 1)", f"(1'b1 ? ({e}) : 8'sd86)", f"16'({e})", f"-({e})", f"~({e})", f"{{2{{{e}}}}}"])
    return s[:m.start(1)] + new + s[m.end(1):]


def main():
    s = open(sys.argv[1]).read(); r = random.Random(int(sys.argv[2]))
    todo = r.randint(1, 4)
    for _ in range(40):
        if not todo: break
        try: s = r.choice([width, sign, operator, constant, edge, around, width, around])(r, s); todo -= 1
        except IndexError: pass   # nothing of this kind here
    sys.stdout.write(s)


if __name__ == "__main__": main()
