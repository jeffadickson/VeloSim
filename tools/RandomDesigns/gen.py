#!/usr/bin/env python3
"""Writes one random SystemVerilog design that is legal, free of races and never reads an unset value.

    gen.py SEED [--size 1.0] [--four] [--known-faults] > t.sv

Every simulator must print the same text for it. How races are kept out:
- Each signal carries the set of clock edges after which it can change: P (rising), N (falling), D (divided clock).
  A register on the divided clock reads only N and D. A latch with its own enable takes enable and data from different edges.
- Combinational logic is a graph without loops between bits, although whole signals and blocks may look like loops.
- `always @(a) b = x` is only made of plain registers that change together.
- A second clock (Q) never changes at the time of another edge, of the reset or of a print.
- A process that waits acts at a clock edge like a register, or 4 time units after one, when nothing else happens (T).
- How often an assertion fails is counted, because the order of printed messages is free.
- A reset that is active from the start loads the start values, because simulators may count its edge at time 0 or not.
- Indexes stay inside their range, divisors are never zero, every variable has a start value.
"""
import argparse, random, re, sys


class Range:   # how the dimension of size n is declared: [n-1+off:off] or [off:off+n-1]
    off, asc, short = 0, False, True
    def rng(s, n): return f"[{s.off}:{s.off+n-1}]" if s.asc else f"[{s.off+n-1}:{s.off}]"
    def at(s, i):
        """The declared index of position i, a number or an expression."""
        if not s.off: return str(i)
        return str(int(i) + s.off) if str(i).isdigit() else f"({i} + {s.off})"
    def part(s, hi, lo): return f"[{lo+s.off}:{hi+s.off}]" if s.asc else f"[{hi+s.off}:{lo+s.off}]"

class Vec(Range):
    def __init__(s, w, signed=False, param=False, word=None): s.w, s.signed, s.param, s.word = w, signed, param, word
    def decl(s):
        if s.word: return s.word
        if s.param: return f"logic {'signed ' if s.signed else ''}[W-1:0]"
        if s.w == 1 and not s.signed: return "logic"
        return f"logic {'signed ' if s.signed else ''}{s.rng(s.w)}"

class En(Vec):   # enumeration
    def __init__(s, name, w, labels, signed=False): super().__init__(w, signed, word=name); s.labels = labels

class Pk(Range):   # packed array of vectors
    # With e, an element has this named type. It keeps its sign then.
    def __init__(s, n, ew, e=None): s.n, s.e, s.w, s.signed = n, e or Vec(ew), n * (e.w if e else ew), False
    def decl(s): return f"{s.e.word} {s.rng(s.n)}" if s.e.word else f"logic {s.rng(s.n)}[{s.e.w-1}:0]"

class St:   # packed structure
    def __init__(s, name, fields): s.name, s.fields, s.w, s.signed = name, fields, sum(t.w for _, t in fields), False
    def decl(s): return s.name

class Un:   # packed union
    def __init__(s, name, fields): s.name, s.fields, s.w, s.signed = name, fields, fields[0][1].w, False
    def decl(s): return s.name

class PkSt(Range):   # packed array of structures
    def __init__(s, n, e): s.n, s.e, s.w, s.signed = n, e, n * e.w, False
    def decl(s): return f"{s.e.name} {s.rng(s.n)}"

class Ua(Range):   # unpacked array
    def __init__(s, n, e): s.n, s.e = n, e
    def decl(s): return s.e.decl()

class Us:   # unpacked structure
    def __init__(s, name, fields): s.name, s.fields = name, fields
    def decl(s): return s.name

class Sig:
    def __init__(s, name, t, src=(), kind="comb"): s.name, s.t, s.src, s.kind = name, t, frozenset(src), kind
    def decl(s): return f"{s.t.decl()} {s.name}" + ((f" [{s.t.n}]" if not s.t.off and not s.t.asc and s.t.short else f" {s.t.rng(s.t.n)}") if isinstance(s.t, Ua) else "")

def is_part(name): return re.search(r":[^\[\]]*\]$", name)   # a range, of which nothing can be selected
def packed(t): return not isinstance(t, (Ua, Us))
def holds_enum(t):
    """A default of another type is applied to each enumeration inside, which needs a cast then."""
    return isinstance(t, En) or isinstance(t, (Pk, PkSt, Ua)) and holds_enum(t.e) or isinstance(t, (St, Un, Us)) and any(holds_enum(x) for _, x in t.fields)


# Functions of c_functions.cpp: name, arguments, result or output.
INT, BYTE, LONG = Vec(32, True, word="int"), Vec(8, True, word="byte"), Vec(64, True, word="longint")
BITS = lambda w, kind="bit": Vec(w, word=f"{kind} [{w-1}:0]")
C_FUNCTIONS = [
    ("c_mix", [INT, INT], INT, None), ("c_byte", [BYTE], BYTE, None), ("c_short", [Vec(16, True, word="shortint"), Vec(8, word="byte unsigned")], Vec(16, True, word="shortint"), None),
    ("c_long", [LONG, INT], LONG, None), ("c_parity", [BITS(70)], Vec(1, word="bit"), None), ("c_next", [BITS(100)], None, BITS(100)), ("c_not", [BITS(40, "logic")], None, BITS(40, "logic"))]


class Ctx:
    """What an expression may read, and what it did read."""
    def __init__(s, sigs, loops=(), funcs=(), locals_=()):
        s.sigs, s.loops, s.funcs, s.locals = list(sigs), list(loops), list(funcs), list(locals_)
        s.read = {}
    def with_(s, **k):
        c = Ctx(k.get("sigs", s.sigs), k.get("loops", s.loops), k.get("funcs", s.funcs), k.get("locals", s.locals))
        c.read = s.read
        return c


class Gen:
    def __init__(g, seed, size, four=False, known_faults=False, plain=False):
        g.r = random.Random(seed); g.seed = seed; g.size = size
        g.default_ok = True
        g.structs = []; g.ustructs = []; g.unions = []; g.pkgfuncs = []; g.pkgparams = []; g.modules = []; g.n = 0
        r = g.r
        g.style = {k: r.random() for k in ("wide", "signed", "arrays", "structs", "pieces", "merge", "latch", "neg", "gate", "div", "async", "partial", "inst", "func", "genfor", "params", "loops", "usel", "enum", "mem", "iface", "task", "clk2", "delay", "ranges", "union", "pack", "math", "hoist", "genif", "instarr", "words", "named",
            "hier", "derived", "rst0", "syncreset", "assert", "import", "text", "containers", "process", "bounds", "joined", "tied", "knots", "writers", "many", "clocks", "reports", "calls", "forces", "fields", "choices")}
        g.four, g.known_faults, g.plain = four, known_faults, plain   # a clock from outside and only what four-state models know
        if g.four:
            g.style.update({k: 0 for k in ("neg", "task", "clk2", "delay", "hoist", "iface", "hier", "derived", "rst0", "syncreset", "assert", "import", "text", "containers", "process", "bounds", "joined", "knots", "writers", "many", "clocks", "reports", "calls", "forces", "fields", "choices")})
            # Four-state models refuse many designs with arrays, so half of the designs go without them.
            if seed % 2: g.style.update({k: 0 for k in ("arrays", "structs", "union", "mem", "words", "math", "async", "instarr", "named", "ranges")})
        if g.plain:   # only what Icarus 12 reads
            g.style.update({k: 0 for k in ("structs", "union", "arrays", "mem", "words", "enum", "named", "math", "task", "delay", "iface", "hier", "derived", "assert", "import", "text", "containers", "process", "bounds",
                                           "joined", "knots", "writers", "many", "reports", "calls", "tied", "ranges", "instarr", "merge", "neg", "clk2", "hoist", "rst0", "syncreset", "clocks")})
        # Logic that can never change is removed only in designs without assertions, so half of the designs with much of it have none.
        if g.style["tied"] > 0.5 and seed % 2: g.style["assert"] = 0
        g.casts = set()   # widths that need a type of their own, because only a cast to a type takes a stream
        g.enums = []; g.named = []; g.head = []; g.delay = ""; g.use2 = False

    def on(g, k, scale=1.0): return g.r.random() < g.style[k] * scale
    def p(g, x): return g.r.random() < x
    def new(g, pre): g.n += 1; return f"{pre}{g.n}"

    # ---- types
    def width(g):
        r = g.r
        if g.on("wide", 0.35): return r.choice([33, 40, 63, 64, 65, 66, 72, 96, 100, 127, 128, 129, 130, 160, 200])
        return r.choice([1, 1, 1, 2, 3, 4, 5, 7, 8, 8, 9, 12, 16, 16, 17, 24, 31, 32, 32])

    def vec(g, param_ok=False):
        r = g.r
        if param_ok and g.on("params", 0.3): return Vec(g.W, g.on("signed", 0.4), True)
        if g.enums and g.on("enum", 0.25): return r.choice(g.enums)
        if g.named and g.on("named", 0.25): return r.choice(g.named)
        if g.p(0.06): return Vec(32, True, word="int")
        if g.p(0.03): return Vec(8, True, word="byte")
        if g.p(0.03): return Vec(64, True, word="longint")
        return Vec(g.width(), g.on("signed", 0.5))

    def ranged(g, t):
        """Gives the dimension of t another range."""
        if isinstance(t, Range) and g.on("ranges", 0.6) and not (isinstance(t, Vec) and (t.w == 1 or t.word or t.param)):
            t.off, t.asc, t.short = g.r.choice([0, 0, 1, 2, 5]), g.p(0.4), g.p(0.5)
        return t
    def ptype(g, param_ok=False): return g.ranged(g.ptype0(param_ok))
    def type(g, param_ok=False): return g.ranged(g.type0(param_ok))

    def named_array(g, sizes, t):
        """A packed array of a named type. Verilator 5.050 takes one of a signed type for signed, which it isn't (IEEE 1800-2023 7.4.1)."""
        return t if t.signed and not g.known_faults else Pk(g.r.choice(sizes), 0, t)

    def ptype0(g, param_ok=False):
        r = g.r
        if g.structs and g.on("structs", 0.3): return r.choice(g.structs)
        if g.unions and g.on("union", 0.3): return r.choice(g.unions)
        if (g.named or g.enums) and g.on("named", 0.2): return g.named_array([2, 3, 4, 5], r.choice(g.named + g.enums))
        if g.on("arrays", 0.25): return Pk(r.choice([2, 3, 4, 4, 5, 8]), r.choice([1, 2, 4, 7, 8, 16, 33, 36, 64, 68]) if g.on("wide") else r.choice([1, 2, 3, 4, 8, 8, 9]))
        if g.structs and g.on("structs", 0.12): return PkSt(r.choice([2, 3, 4]), r.choice(g.structs))
        return g.vec(param_ok)

    def type0(g, param_ok=False):
        r = g.r
        if g.on("arrays", 0.22): return Ua(r.choice([2, 3, 4, 4, 5, 8, 16]), g.ptype())
        if g.ustructs and g.on("structs", 0.12): return r.choice(g.ustructs)
        return g.ptype(param_ok)

    def make_structs(g):
        r = g.r
        for i in range(r.randint(1, 3)):
            fs = []
            for j in range(r.randint(2, 5)):
                if g.structs and g.p(0.2): t = r.choice(g.structs)
                elif g.p(0.2): t = Pk(r.choice([2, 3, 4]), r.choice([2, 4, 8, 9]))
                elif (g.named or g.enums) and g.on("named", 0.5):
                    t = r.choice(g.named + g.enums)
                    if g.p(0.4): t = g.named_array([2, 3, 4], t)
                else: t = Vec(g.width(), g.on("signed", 0.3))
                fs.append((f"f{j}", t))
            g.structs.append(St(f"s{i}_t", fs))
        for i in range(r.randint(1, 2) if g.on("union") else 0):
            w = r.choice([8, 12, 16, 24, 32, 36, 64, 72, 128]); fs = [Vec(w, g.on("signed", 0.4))]
            for n in r.sample([2, 4, 3, 8], 2):
                if w % n == 0: fs.append(Pk(n, w // n))
            a = r.randint(1, w - 1); half = St(f"h{i}_t", [("hi", Vec(w - a, g.on("signed", 0.4))), ("lo", Vec(a, g.on("signed", 0.4)))])
            g.structs.append(half); fs.append(half)
            fs += [x for x in g.structs[:-1] if x.w == w]; r.shuffle(fs)
            g.unions.append(Un(f"n{i}_t", [(f"m{j}", t) for j, t in enumerate(fs)]))
        if g.p(0.4) and not g.plain:
            g.ustructs.append(Us("u0_t", [(f"f{j}", g.ptype()) for j in range(r.randint(2, 4))]))

    def make_enums(g):
        r = g.r
        for i in range(r.randint(1, 2) if g.on("enum") else 0):
            w = r.choice([1, 2, 2, 3, 3, 4, 8]); vs = r.sample(range(1 << w), min(1 << w, r.randint(2, 6)))
            g.enums.append(En(f"e{i}_t", w, [(f"E{i}_{j}", v) for j, v in enumerate(vs)], g.on("signed", 0.4)))
        for i in range(r.randint(1, 3) if g.on("named") else 0): g.named.append(Vec(min(g.width(), 72), g.p(0.6), word=f"v{i}_t"))

    def typedefs(g):
        out = [f"typedef enum logic {'signed ' if e.signed else ''}[{e.w-1}:0] {{{', '.join(f'{n} = {e.w}' + chr(39) + ('sh' if e.signed else 'h') + f'{v:x}' for n, v in e.labels)}}} {e.word};" for e in g.enums]
        out += [f"typedef logic {'signed ' if v.signed else ''}[{v.w-1}:0] {v.word};" for v in g.named]
        for s in g.structs + g.unions + g.ustructs:
            body = " ".join(f"{t.decl()} {n};" for n, t in s.fields)
            out.append(f"typedef {'union' if isinstance(s, Un) else 'struct'} {'packed ' if not isinstance(s, Us) else ''}{{{body}}} {s.name};")
        return out

    # ---- constants
    def const(g, w, signed=False):
        r = g.r
        v = r.choice([0, 1, (1 << w) - 1, 1 << (w - 1), r.getrandbits(w), r.getrandbits(w), r.getrandbits(w)])
        b = r.choice("hhd") if w <= 32 else "h"
        s = "s" if signed else ""
        return f"{w}'{s}{b}{v:x}" if b == "h" else f"{w}'{s}{b}{v}"

    def init(g, t):
        # A default goes on to the fields of a structure, which Verilator misses.
        if isinstance(t, Ua) and holds_enum(t.e) and not isinstance(t.e, En): v = g.init(t.e); return "'{" + ", ".join([v] * t.n) + "}"
        if isinstance(t, Ua): return "'{default:" + ("'0" if isinstance(t.e, (St, PkSt, Un)) else g.init(t.e)) + "}"
        if isinstance(t, Us): return "'{" + ", ".join(g.init(x) for _, x in t.fields) + "}"
        if isinstance(t, En): return g.r.choice(t.labels)[0] if g.p(0.8) else f"{t.word}'({g.const(t.w)})"
        if g.p(0.25): return "'0"
        if isinstance(t, St) and g.p(0.4): return "'{" + ", ".join(f"{n}:{g.init(x)}" for n, x in t.fields) + "}"
        if isinstance(t, Vec) and t.param: return g.const(8)
        return g.const(t.w, t.signed)

    # ---- reads
    def index(g, n, c, d=0):
        """An index that is always below n."""
        r = g.r
        ls = [l for l, m in c.loops if m <= n]
        if ls and g.p(0.6): return r.choice(ls)
        if g.p(0.35): return str(r.randrange(n))
        k = n.bit_length() - 1
        if n == 1 << k and k:
            v = [s for s in c.sigs if isinstance(s.t, Vec) and s.t.w >= k and not s.t.word]
            if v:
                s = r.choice(v); c.read[s.name] = s
                lo = r.randint(0, s.t.w - k)
                return f"{s.name}{s.t.part(lo+k-1, lo)}" if s.t.w > 1 or s.t.signed else s.name
        e, w, sg = g.expr(max(d - 1, 0), c)
        return f"(32'(unsigned'({e})) % {n})"

    def sub(g, name, t, c, d, depth=0):
        """Text, width and sign of a packed piece of a place."""
        r = g.r
        if isinstance(t, Ua): return g.sub(f"{name}[{t.at(g.index(t.n, c, d))}]", t.e, c, d, depth + 1)
        if isinstance(t, Us):
            n, x = r.choice(t.fields); return g.sub(f"{name}.{n}", x, c, d, depth + 1)
        stop = g.p(0.45)
        if stop: return name, t.w, t.signed
        if isinstance(t, (St, Un)):
            n, x = r.choice(t.fields); return g.sub(f"{name}.{n}", x, c, d, depth + 1)
        if isinstance(t, PkSt): return g.sub(f"{name}[{t.at(g.index(t.n, c, d))}]", t.e, c, d, depth + 1)
        if isinstance(t, Pk): return g.sub(f"{name}[{t.at(g.index(t.n, c, d))}]", t.e, c, d, depth + 1)
        if t.w == 1 or t.word or is_part(name): return name, t.w, t.signed
        q = r.random()
        if q < 0.35:
            hi = r.randrange(t.w); lo = r.randint(0, hi)
            return f"{name}{t.part(hi, lo)}", hi - lo + 1, False
        if q < 0.65: return f"{name}[{t.at(g.index(t.w, c, d))}]", 1, False
        if q < 0.85:
            k = r.randint(1, min(t.w, 40))
            if g.p(0.25): return f"{name}[({g.index(t.w-k+1, c, d) if t.w > k else 0}) + {k-1+t.off} -: {k}]", k, False
            return f"{name}[{t.at(g.index(t.w-k+1, c, d) if t.w > k else 0)} +: {k}]", k, False
        return name, t.w, t.signed

    def leaf(g, c, d=0):
        r = g.r
        q = r.random()
        if c.locals and q < 0.25:
            n, t = r.choice(c.locals); return g.sub(n, t, c, d)
        if c.loops and q < 0.32:
            return r.choice(c.loops)[0], 32, True
        if q < 0.42 or not c.sigs:
            w = g.width() if g.p(0.3) else r.randint(1, 16); s = g.on("signed", 0.4)
            return g.const(w, s), w, s
        if g.enums and q < 0.44 and g.on("enum"):
            e = r.choice(g.enums); return r.choice(e.labels)[0], e.w, e.signed
        if g.modparams and q < 0.46:
            n, w, s = r.choice(g.modparams); return n, w, s
        s = r.choice(c.sigs[-6:]) if g.p(0.3) else r.choice(c.sigs)
        c.read[s.name] = s
        return g.sub(s.name, s.t, c, d)

    # ---- expressions
    def bit(g, d, c):
        e, w, s = g.expr(d, c)
        if w == 1: return e
        return g.r.choice([f"(|{e})", f"(^{e})", f"({e} != 0)", f"(&{e})"])

    def expr(g, d, c):
        r = g.r
        if d <= 0 or g.p(0.12): return g.leaf(c, d)
        q = r.random(); X = lambda k=1: g.expr(d - k, c)
        if q < 0.30:
            a, wa, sa = X(); b, wb, sb = X()
            op = r.choice(["+", "-", "&", "|", "^", "^", "+", "-", "*", "~^"])
            if op == "*" and (wa + wb > 140 and not g.on("math") or max(wa, wb) > 256): op = "^"
            return f"({a} {op} {b})", max(wa, wb), sa and sb
        if q < 0.42:
            a, wa, sa = X(); b, wb, sb = X()
            return f"({a} {r.choice(['==', '!=', '<', '<=', '>', '>='])} {b})", 1, False
        if q < 0.50:
            a, w, s = X(); op = r.choice(["<<", ">>", ">>>", "<<<", ">>>"])
            if g.p(0.4): b = str(r.randrange(w + 2))
            else:
                b, wb, sb = X(2)
                if g.p(0.7) and wb > 5: b = f"5'({b})"
            return f"({a} {op} {b})", w, s
        if q < 0.60:
            a, wa, sa = X(); b, wb, sb = X()
            return f"({g.bit(d-2, c)} ? {a} : {b})", max(wa, wb), sa and sb
        if q < 0.70:
            ps = [X(r.choice([1, 2])) for _ in range(r.randint(2, 4))]
            # Loop variables and unsized numbers have a width too, so all parts are legal.
            w = sum(p[1] for p in ps)
            if w > 260: ps = ps[:1]; w = ps[0][1]
            return "{" + ", ".join(p[0] for p in ps) + "}", w, False
        if q < 0.73:
            a, w, s = X(); n = r.randint(2, 5)
            if w * n > 260: return a, w, s
            return f"{{{n}{{{a}}}}}", w * n, False
        if q < 0.79:
            a, w, s = X(); op = r.choice(["~", "-", "!", "&", "|", "^", "~&", "~|", "~^"])
            return (f"({op}{a})", w, s) if op in "~-" else (f"({op}{a})", 1, False)
        if q < 0.84:
            a, w, s = X(); n = g.width()
            if n < w and ">>" in a: return a, w, s   # Verilator 5.050 loses bits of a narrower cast of a shift
            return f"{n}'({a})", n, s
        if q < 0.89:
            a, w, s = X()
            if g.style["signed"] < 0.2: return a, w, s
            return (f"$signed({a})", w, True) if g.p(0.7) else (f"$unsigned({a})", w, False)
        if q < 0.91:
            a, wa, sa = X(); b, wb, sb = X()
            if max(wa, wb) > 64 and not g.on("math"): return a, wa, sa
            # An odd divisor is never zero.
            o = f"{wb}'{'s' if sb else ''}d1" if wb > 1 or not sb else None
            if o is None or (sb and wb < 3): return a, wa, sa
            return f"({a} {r.choice('/%')} ({b} | {o}))", max(wa, wb), sa and sb
        if q < 0.935:
            a, w, s = X()
            if g.plain: return f"(^{a})", 1, False
            if w > 24: a, w, s = f"8'({a})", 8, s
            items = []
            for _ in range(r.randint(1, 4)):
                k = r.random()
                if k < 0.4: items.append(g.const(w))
                elif k < 0.7: items.append(f"{w}'b" + "".join(r.choice("01??") for _ in range(w)))
                else:
                    lo = r.getrandbits(w); hi = r.randint(lo, (1 << w) - 1); items.append(f"[{w}'d{lo}:{w}'d{hi}]")
            return f"({w}'({a}) inside {{{', '.join(items)}}})" if not s else f"(unsigned'({a}) inside {{{', '.join(items)}}})", 1, False
        if q < 0.95:
            a, w, s = X()
            if w > 24: a, w = f"8'({a})", 8
            m = [p for p in g.maskparams if p[1] == w]
            pat = r.choice(m)[0] if m and g.p(0.7) else f"{w}'b" + "".join(r.choice("01?") for _ in range(w))
            return f"({a} {r.choice(['==?', '!=?'])} {pat})", 1, False
        if q < 0.953 and g.on("math"):
            a, w, s = X(); return f"{w}'({a} ** {r.randint(0, 4)})", w, s   # Verilator 5.050 calculates a square with the width of its operand
        if q < 0.965:
            a, w, s = X(); return f"{r.choice(['$countones', '$countones', '$clog2'] if not g.four else ['$signed', '$unsigned'])}({a})", 32 if not g.four else w, True
        if q < 0.975:
            a, w, s = X(); return (f"(^{a})" if g.four else f"{r.choice(['$onehot', '$onehot0'])}({a})"), 1, False
        if q < 0.977:
            a, w, s = g.leaf(c, d)
            if g.plain or any(isinstance(x.t, Vec) and x.t.param and a == x.name for x in c.sigs): return a, w, s   # W may differ between instances
            g.casts.add(w)
            return f"(b{w}_t'({{<<{r.choice(['', ''] + [x for x in ('2', '4', '8', '3') if int(x) < w])}{{{a}}}}}) | 1'd0)", w, False   # Verilator misplaces a source of less than a slice
        if q < 0.985:
            return f"({g.bit(d-1, c)} {r.choice(['&&', '||'])} {g.bit(d-1, c)})", 1, False
        fs = [f for f in c.funcs if not f.get("out")]
        if fs:
            f = r.choice(fs)
            for s in f["reads"]: c.read[s.name] = s
            return f"{f['name']}(" + ", ".join(g.value(t, d - 2, c) for t in f["args"]) + ")", f["ret"].w, f["ret"].signed
        return X()

    def value(g, t, d, c):
        """An expression for a whole place of type t."""
        r = g.r
        if isinstance(t, (Ua, Us)):
            same = [s for s in c.sigs if s.t is t or (isinstance(t, Ua) and isinstance(s.t, Ua) and s.t.n == t.n and s.t.e.decl() == t.e.decl())]
            if same and g.p(0.6):
                s = r.choice(same); c.read[s.name] = s
                if g.p(0.3) and len(same) > 1:
                    o = r.choice(same); c.read[o.name] = o
                    return f"({g.bit(1, c)} ? {s.name} : {o.name})"
                return s.name
            big = [s for s in c.sigs if isinstance(t, Ua) and isinstance(s.t, Ua) and s.t.n > t.n and s.t.e.decl() == t.e.decl()]
            if big and g.on("bounds"):
                s = r.choice(big); c.read[s.name] = s; k = r.randint(0, s.t.n - t.n); return s.name + (f"[{k}:{k + t.n - 1}]" if not s.t.off and s.t.short else s.t.part(k + t.n - 1, k))
            if isinstance(t, Ua):
                if t.n > 16 and holds_enum(t.e): v = g.value(t.e, d - 1, c); return "'{" + ", ".join([v] * t.n) + "}"
                if t.n > 16: return "'{default:" + ("'0" if isinstance(t.e, (St, PkSt, Un)) else g.value(t.e, d - 1, c)) + "}"
                if g.p(0.2) and g.default_ok and not isinstance(t.e, (St, PkSt, Us, Un)) and (isinstance(t.e, En) or not holds_enum(t.e)):
                    return "'{default:" + g.value(t.e, d - 1, c) + "}"
                return "'{" + ", ".join(g.value(t.e, d - 1, c) for _ in range(t.n)) + "}"
            return "'{" + ", ".join(f"{n}:{g.value(x, d-1, c)}" for n, x in t.fields) + "}"
        if isinstance(t, En):
            same = [s for s in c.sigs if s.t is t]
            if same and g.p(0.3): x = r.choice(same); c.read[x.name] = x; return x.name
            return r.choice(t.labels)[0] if g.p(0.4) else f"{t.word}'({t.w}'({g.expr(d, c)[0]}))"
        if isinstance(t, St) and g.p(0.35):
            return "'{" + ", ".join(f"{n}:{g.value(x, d-1, c)}" for n, x in t.fields) + "}"
        if g.p(0.03): return r.choice(["'0", "'1"])
        return g.expr(d, c)[0]

    # Known gap: '{default:{a, b}} is refused, '{default:({a, b})} is not.
    def paren(g, e): return f"({e})" if e.startswith("{") else e

    # ---- writes
    def target(g, name, t, c, whole=0.4):
        """A place inside name and its type."""
        r = g.r
        if g.p(whole): return name, t
        if isinstance(t, (Ua, PkSt)): return g.target(f"{name}[{t.at(g.index(t.n, c, 1))}]", t.e, c, 0.6)
        if isinstance(t, (St, Us, Un)):
            n, x = r.choice(t.fields); return g.target(f"{name}.{n}", x, c, 0.7)
        if isinstance(t, Pk): return g.target(f"{name}[{t.at(g.index(t.n, c, 1))}]", t.e, c, 0.7)
        if t.w == 1 or t.word or is_part(name): return name, t
        q = r.random()
        if q < 0.4:
            hi = r.randrange(t.w); lo = r.randint(0, hi); return f"{name}{t.part(hi, lo)}", Vec(hi - lo + 1)
        if q < 0.7: return f"{name}[{t.at(g.index(t.w, c, 1))}]", Vec(1)
        k = r.randint(1, min(t.w, 40))
        return f"{name}[{t.at(g.index(t.w-k+1, c, 1) if t.w > k else 0)} +: {k}]", Vec(k)

    def assign(g, tg, op, c, d=None):
        r = g.r
        s = r.choice(tg)
        if len(tg) > 1 and g.p(0.08):
            a, b = r.sample(tg, 2)
            exposed = "." in a.name + b.name   # Verilator 5.050 loses values of interface variables that such a store also reads
            if (not exposed or g.known_faults) and packed(a.t) and packed(b.t) and not isinstance(a.t, En) and not isinstance(b.t, En):
                return [f"{{{a.name}, {b.name}}} {op} {g.delay if op == '<=' else ''}{g.expr(3, c)[0]};"]
        n, t = g.target(s.name, s.t, c, 1 if g.delay and op == "<=" else 0.4)   # Verilator mixes up delayed stores to overlapping parts
        if op == "=" and isinstance(t, Vec) and not isinstance(t, En) and g.p(0.08):
            return [f"{n} {r.choice(['+=', '^=', '|=', '-=', '&='])} {g.expr(2, c)[0]};"]
        if op == "=" and not packed(t): c = c.with_(sigs=[x for x in c.sigs if x.name != s.name])   # Verilator writes such an array while it still reads it
        return [f"{n} {op} {g.delay if op == '<=' else ''}{g.value(t, r.randint(1, 4) if d is None else d, c)};"]

    def stmts(g, tg, op, c, d, n=None):
        out = []
        for _ in range(n or g.r.randint(1, 3)): out += g.stmt(tg, op, c, d)
        return out

    def stmt(g, tg, op, c, d):
        r = g.r; q = r.random()
        if d <= 0 or q < 0.40: return g.assign(tg, op, c)
        B = lambda x=None: ["  " + l for l in g.stmts(tg, op, x or c, d - 1)]
        if q < 0.62:
            out = [f"if ({g.bit(2, c)}) begin"] + B() + ["end"]
            while g.p(0.3): out[-1] = f"end else if ({g.bit(2, c)}) begin"; out += B() + ["end"]
            if g.p(0.45): out[-1] = "end else begin"; out += B() + ["end"]
            return out
        if q < 0.78:
            e, w, s = g.expr(2, c)
            if w > 6 or s: w = r.randint(1, 5); e = f"{w}'({e})"; e = f"unsigned'({e})" if s else e
            z = g.p(0.35); kw = "casez" if z else r.choice(["case", "case", "unique case", "priority case"])
            ins = z and g.p(0.4) and not g.four and not g.plain
            if ins: kw = "case"
            out = [f"{kw} ({e}){' inside' if ins else ''}"]; seen = set()
            for _ in range(r.randint(1, 5)):
                if z:
                    ls = [f"{w}'b" + "".join(r.choice("01?") for _ in range(w)) for _ in range(r.randint(1, 2))]
                    m = [p for p in g.maskparams if p[1] == w]
                    if m and g.p(0.5): ls = [r.choice(m)[0]]
                else:
                    ls = [f"{w}'d{v}" for v in {r.getrandbits(w) for _ in range(r.randint(1, 3))} - seen]
                    seen |= {int(l.split("d")[1]) for l in ls}
                    if not ls: continue
                out += [f"  {', '.join(ls)}: begin"] + ["  " + l for l in B()] + ["  end"]
            if g.p(0.6) or len(out) == 1: out += ["  default: begin"] + ["  " + l for l in B()] + ["  end"]
            return out + ["endcase"]
        if q < 0.93 and g.style["loops"] > 0.15 and len(c.loops) < 2:
            sizes = [s.t.n for s in tg if isinstance(s.t, (Ua, Pk, PkSt))] + [s.t.w for s in tg if isinstance(s.t, Vec) and s.t.w < 40] + [4, 3]
            room = 512 // (c.loops[0][1] if c.loops else 1)   # nested loops over large arrays take simulators minutes
            sizes = [n for n in sizes if n <= max(room, 4)]
            n = r.choice(sizes); v = g.new("i")
            fe = [s for s in tg if isinstance(s.t, (Ua, Pk, PkSt)) and s.name.isidentifier() and s.t.n <= room]
            if fe and g.p(0.3):
                s = r.choice(fe); o = s.t.off
                return [f"foreach ({s.name}[{v}]) begin"] + ["  " + l for l in g.stmts(tg, op, c.with_(loops=c.loops + [(f"({v} - {o})" if o else v, s.t.n)]), d - 1)] + ["end"]
            if g.p(0.15) and not g.plain:
                c2 = c.with_(loops=c.loops + [(v, n)]); q = r.random()
                body = ["    " + l for l in g.stmts(tg, op, c2, d - 1)] + [f"    {v}++;"]
                hd, tl = (f"while ({v} < {n}) begin", "end") if q < 0.4 else (f"repeat ({n}) begin", "end") if q < 0.7 else ("do begin", f"end while ({v} < {n});")
                return ["begin", f"  automatic int {v} = 0;", "  " + hd] + body + ["  " + tl, "end"]
            c2 = c.with_(loops=c.loops + [(v, n)])
            hd = f"for (int {v} = 0; {v} < {n}; {v}++) begin" if g.p(0.75) else f"for (int {v} = {n-1}; {v} >= 0; {v}--) begin"
            body = ["  " + l for l in g.stmts(tg, op, c2, d - 1)]
            if g.p(0.12) and not g.plain: body.append(f"  if ({g.bit(1, c2)}) {r.choice(['break', 'continue'])};")
            return [hd] + body + ["end"]
        if g.plain: return g.stmts(tg, op, c, d - 1)
        # A block with a local variable.
        t = g.vec() if g.p(0.6) else g.ptype(); v = g.new("v")
        out = ["begin", f"  automatic {t.decl()} {v} = {g.value(t, 2, c)};"]
        tk = [f for f in c.funcs if f.get("out")]
        if tk and g.p(0.6):   # a task or function that writes the local variable
            f = r.choice(tk); t = f["out"]; args = ", ".join([g.value(x, 2, c) for x in f["args"]] + [v])
            out = ["begin", f"  automatic {t.decl()} {v} = {g.init(t)};", f"  {'void' + chr(39) + '(' if f['ret'] else ''}{f['name']}({args}){')' if f['ret'] else ''};"]
        c2 = c.with_(locals=c.locals + [(v, t)])
        loc = Sig(v, t)
        if g.p(0.6): out += ["  " + l for l in g.stmt([loc], "=", c2, d - 1)]
        return out + ["  " + l for l in g.stmts(tg, op, c2, d - 1)] + ["end"]

    # ---- module parts
    def function(g, sigs):
        r = g.r; f = {"name": g.new("fn"), "args": [g.ptype() for _ in range(r.randint(1, 3))], "ret": g.ptype(), "reads": []}
        names = [f"a{i}" for i in range(len(f["args"]))]
        ls = list(zip(names, f["args"]))
        rs = [r.choice(sigs)] if sigs and g.p(0.25) else []
        c = Ctx(rs, locals_=ls)
        out = [f"function automatic {f['ret'].decl()} {f['name']}(" + ", ".join(f"input {t.decl()} {n}" for n, t in ls) + ");"]
        res = Sig("res", f["ret"])
        out += [f"  {f['ret'].decl()} res = {g.value(f['ret'], 2, c)};"]
        c = c.with_(locals=ls + [("res", f["ret"])])
        out += ["  " + l for l in g.stmts([res], "=", c, 2)]
        if g.p(0.2): out += [f"  if ({g.bit(2, c)}) return {g.value(f['ret'], 2, c)};"]
        f["reads"] = list(c.read.values())
        return f, out + ["  return res;", "endfunction"]

    def task(g):
        r = g.r; f = {"name": g.new("tk"), "args": [g.ptype() for _ in range(r.randint(1, 3))], "ret": Vec(32, True, word="int") if g.p(0.4) else None, "reads": [], "out": g.ptype()}
        ls = [(f"a{i}", t) for i, t in enumerate(f["args"])]; c = Ctx([], locals_=ls); t = f["out"]
        kw = "function automatic int" if f["ret"] else "task automatic"
        out = [f"{kw} {f['name']}(" + ", ".join(f"input {t_.decl()} {n}" for n, t_ in ls) + f", {r.choice(['output', 'inout'])} {t.decl()} z);", f"  z = {g.value(t, 2, c)};"]
        out += ["  " + l for l in g.stmts([Sig("z", t)], "=", c.with_(locals=ls + [("z", t)]), 2)]
        return f, out + (["  return 1;", "endfunction"] if f["ret"] else ["endtask"])

    def comb(g, m, sigs, k):
        """One group of combinational targets. Returns new signals and items (block kind, text lines, reads)."""
        r = g.r; c = Ctx(sigs, funcs=m["funcs"])
        q = r.random()
        if q < 0.28:                                                     # one continuous assignment
            s = Sig(g.new("w"), g.type(True)); it = f"assign {s.name} = {g.value(s.t, r.randint(1, 5), c)};"
            items = [("assign", [it])]; new = [s]
            if g.on("genif", 0.4):
                k = r.choice([8, 9, 12, 13, 16, 34]); q = f"always_comb {s.name} = {g.value(s.t, 2, c)};"
                n1, n2 = g.new("gb"), g.new("gb")
                items = [("gen", [f"if (W >= {k}) begin : {n1}", "  " + it, f"end else begin : {n2}", "  " + q, "end"] if g.p(0.5) else
                          ["case (W)", f"  {k}, {k+1}: begin : {n1}", "    " + it, "  end", f"  default: begin : {n2}", "    " + q, "  end", "endcase"])]
        elif q < 0.28 + 0.2 * g.style["pieces"]:                         # pieces that may read earlier pieces
            t = g.type()
            while isinstance(t, Un) or isinstance(t, Vec) and (t.w < 2 or t.word): t = g.type()
            s = Sig(g.new("x"), t); items = []; done = []
            if isinstance(t, (Ua, PkSt)): ps = [(f"{s.name}[{t.at(i)}]", t.e) for i in range(t.n)]
            elif isinstance(t, Pk): ps = [(f"{s.name}[{t.at(i)}]", t.e) for i in range(t.n)]
            elif isinstance(t, (St, Us)): ps = [(f"{s.name}.{n}", x) for n, x in t.fields]
            else:
                cuts = sorted({0, t.w} | {r.randint(1, t.w - 1) for _ in range(r.randint(1, 3))})
                ps = [(f"{s.name}{t.part(b-1, a)}", Vec(b - a)) for a, b in zip(cuts, cuts[1:])]
            r.shuffle(ps); proc = g.p(0.3)
            for n, x in ps:
                cc = c.with_(locals=[(a, y) for a, y in done if not isinstance(y, Vec) or a[-1] != "]" or True] if g.p(0.6) else [])
                cc.locals = [(a, y) for a, y in cc.locals]
                if done and g.p(0.5): cc.loops = []
                txt = g.piece_value(x, r.randint(1, 3), cc)
                if proc: items.append(("comb", [f"{n} = {txt};"]))
                else: items.append(("assign", [f"assign {n} = {txt};"]))
                done.append((n, x))
            new = [s]
        elif q < 0.28 + 0.2 * g.style["pieces"] + 0.15 * g.style["genfor"]:   # generate loop, maybe a chain
            n = r.choice([2, 3, 4, 8]); v = g.new("g")
            t = Pk(n, r.choice([1, 2, 8, 9, 33, 65])) if g.p(0.6) else Ua(n, g.ptype())
            g.ranged(t); el = lambda i: f"{s.name}[{t.at(i)}]"
            s = Sig(g.new("y"), t); prev = f"{s.name}[{v}-1+{t.off}]"; et = t.e
            c2 = c.with_(loops=[(v, n)])
            nm = g.new("gb"); chain = g.p(0.5)
            body = g.value(et, 3, c2)
            if chain:
                a = g.value(et, 2, c2.with_(locals=[(prev, et)]))
                lines = [f"for (genvar {v} = 0; {v} < {n}; {v}++) begin : {nm}", f"  if ({v} == 0) assign {el(v)} = {g.value(et, 2, c)};", f"  else assign {el(v)} = {a};", "end"]
            elif g.p(0.5): lines = [f"for (genvar {v} = 0; {v} < {n}; {v}++) begin : {nm}", f"  always_comb {el(v)} = {body};", "end"]
            else: lines = [f"for (genvar {v} = 0; {v} < {n}; {v}++) begin : {nm}", f"  assign {el(v)} = {body};", "end"]
            items = [("gen", lines)]; new = [s]
        else:                                                            # a block
            new = [Sig(g.pre + g.new("c"), g.type(True)) for _ in range(r.choice([1, 1, 2, 3]))]
            body = [f"{s.name} = {g.value(s.t, r.choice([0, 0, 1, 2]), c)};" for s in new]
            c2 = c.with_(sigs=sigs + new) if g.p(0.6) else c
            body += g.stmts(new, "=", c2, r.randint(1, 3), r.randint(1, 4))
            for s in new: c.read.pop(s.name, None)
            fr = any(x["reads"] for x in m["funcs"])
            kind = "comb" if fr or g.p(0.5) else r.choice(["star", "list"])
            if kind != "comb" and not c.read: kind = "comb"
            if kind == "list" and not all(packed(s.t) for s in c.read.values()): kind = "star"   # an event can't be a whole unpacked variable
            items = [(kind, body)]
        src = frozenset().union(*[s.src for s in c.read.values()]) if c.read else frozenset()
        for s in new: s.src = src
        rd = list(c.read)
        return new, [(k_, b, rd) for k_, b in items]

    def piece_value(g, t, d, c): return g.value(t, d, c)

    def block(g, kind, body, reads):
        if kind in ("assign", "gen", "raw"): return body
        if kind == "comb" or g.four or g.plain: hd = "always_comb"
        elif kind == "star": hd = g.r.choice(["always @*", "always @(*)"])
        else: hd = "always @(" + g.r.choice([" or ", ", "]).join(reads + ["t0"]) + ")"   # t0 runs it once, whatever happens at time 0
        return [hd + " begin"] + ["  " + b for b in body] + ["end"]

    def module(g, name, children, top=False):
        r = g.r; m = {"name": name, "funcs": [], "W": 8}
        g.W = r.choice([8, 8, 12, 16, 33, 70]); g.modparams = []; g.maskparams = []
        params = [f"parameter int W = {g.W}"]
        if g.on("params", 0.7):
            w = r.randint(3, 40); s = g.p(0.3); n = "P0"; g.modparams.append((n, w, s))
            params.append(f"parameter logic {'signed ' if s else ''}[{w-1}:0] {n} = {g.const(w)}")
        if g.on("params", 0.7):
            w = r.choice([3, 4, 5, 8]); g.maskparams.append(("M0", w))
            params.append(f"parameter logic [{w-1}:0] M0 = {w}'b" + "".join(r.choice("01?") for _ in range(w)))
        m["params"] = list(g.modparams); m["masks"] = list(g.maskparams); m["W"] = g.W
        g.modparams = g.modparams + g.pkgparams; m["funcs"] += g.pkgfuncs
        ins = [Sig(f"in{i}", g.type(True), "PN", "in") for i in range(r.randint(2, 5))]
        decl = []; items = []; pure = []; consts = []
        regs = []; bus = g.new("b") if g.on("iface", 0.5) else None; inside = []
        port = not top and g.on("iface", 0.5)   # the inputs and outputs come in an interface
        if port:
            for s in ins: s.name = "p." + s.name
        for i in range(max(2, int(r.randint(2, 7) * g.size))):
            dom = "P"
            if g.on("neg", 0.25): dom = "N"
            elif g.on("div", 0.25): dom = "D"
            elif g.on("gate", 0.3): dom = "G"
            elif g.use2 and g.on("clk2", 0.4): dom = "Q"
            t = Ua(r.choice([32, 64, 64, 100, 256]), g.ptype()) if not g.delay and g.on("mem", 0.25) else g.ptype(True) if g.delay else g.type(True)
            regs.append((Sig((bus + "." if bus and g.p(0.5) else "") + g.new("r"), t, "" if g.delay else "P" if dom == "G" else dom, "reg"), dom))
        waits = [Sig(g.new("z"), g.ptype(), kind="wait") for _ in range(r.randint(1, 3) if g.on("process", 0.6) and not g.delay else 0)]
        counts = [Sig(g.new("ac"), INT, "" if g.delay else "N", "count") for _ in range(r.randint(1, 4) if g.on("assert", 0.6) else 0)]
        doms = {d for _, d in regs}
        def declare(s, tail):
            """Declares s here or, if its name says so, in this module's interface."""
            if bus and s.name.startswith(bus + "."):
                inside.append((Sig(s.name[len(bus) + 1:], s.t).decl() + tail).replace("[W-1:0]", f"[{g.W}-1:0]"))
            else: decl.append(s.decl() + tail)
        start = {s.name: g.init(s.t) for s, _ in regs}
        for s, _ in regs:
            if g.unset(s.t): start[s.name] = g.zero(s.t); declare(s, ";")
            else: declare(s, f" = {start[s.name]};")
        for s in counts: decl.append(f"int {s.name} = 0, {s.name}_n = 0, {s.name}_c = 0;"); items.append([f"always @(negedge clk) {s.name} <= {g.delay}{s.name}_c;"])   # Verilator 5.050 runs actions too early
        for i in range(r.randint(1, 2) if g.on("task", 0.6) else 0):
            f, t = g.task(); m["funcs"].append(f); items.append(t)
        for i in range(2 if g.on("func") else 0):
            f, t = g.function([s for s in ins if packed(s.t)]); m["funcs"].append(f); items.append(t)
            if not f["reads"] and g.p(0.7): pure += [(f, t)] * r.choice([1, 1, 2])
        ties = g.tied(decl, items) if g.on("tied") else []; m["ties"] = ties
        if not g.four: items += g.tied_writes("", m)
        own = []
        for style, make in (("text", g.text_function), ("containers", g.container_function)):
            if g.on(style, 0.6): f, t = make(); own.append(f); items.append(t)
        own += [f for f in m["funcs"] if not f.get("out") and f["name"].startswith("fn") and "::" not in f["name"] and f not in g.pkgfuncs]; m["funcs"] += [f for f in own if f not in m["funcs"]]
        # f reads signals only through always_comb and assign, see comb()
        sigs = ins + [s for s, _ in regs] + counts + ties
        if not top and g.on("hier", 0.4): m["up"] = True; sigs += [Sig(r.choice(["t.", "$root.t."]) + "s0", Vec(64), "PN", "up")]
        for s in waits:   # the code comes later, when all signals are known
            q = g.process_kind(); s.wait = q; s.src = frozenset(q[1]); m["late"] = m.get("late") or q[1] == "T"; decl.append(f"{s.decl()} = {g.init(s.t)};")
        sigs += waits
        if "D" in doms:
            decl.append("logic dclk = 0;"); decl.append("logic [1:0] dcnt = 0;")
            if g.p(0.5): items.append(["always @(posedge clk) dclk <= ~dclk;"])
            else: items.append(["always_ff @(posedge clk) begin", "  dcnt <= dcnt + 1;", "  dclk <= dcnt[1];", "end"])
        nblocks = max(2, int(r.randint(2, 7) * g.size)); combs = []; kids = list(children); insts = []
        latch_ok = g.style["latch"] > 0.4 and not g.sampled
        ck = m["clocks"] = g.clocks(m, doms, decl, items, latch_ok)
        sigs += ck["data"]
        for k in range(nblocks):
            if kids and g.on("inst", 0.5) or (kids and k == nblocks - 1):
                ch = r.choice(kids)
                for _ in range(r.choice([1, 1, 2, 3])): sigs += g.instance(ch, sigs, decl, items, m, doms)
                if g.p(0.5): kids.remove(ch)
                continue
            if latch_ok and g.p(0.12):
                s = Sig(g.new("l"), g.type(), "Nn"); c = Ctx(sigs); q = r.random()
                alone = g.four or g.plain or g.p(0.6)   # nothing else may write what an always_latch writes
                if alone: decl.append(f"{s.decl()} = {g.init(s.t)};")
                else: decl.append(f"{s.decl()};"); items.append([f"initial {s.name} = {g.init(s.t)};"])   # the latch stores again after this
                if not g.four and g.p(0.25):   # open only until the nonblocking stores of the start
                    en = g.new("en"); decl.append(f"logic {en} = 1;"); items.append([f"initial {en} <= 0;"])
                    items.append([f"{'always_latch' if alone else 'always @*'} if ({en}) {s.name} {r.choice(['=', '<='])} {g.init(s.t)};"]); s.src = frozenset(); sigs.append(s); m["latch"] = True; continue
                pr = [x for x, d in regs if d == "P" and isinstance(x.t, Vec)]
                nr = [x for x, d in regs if d == "N" and isinstance(x.t, Vec) and x.name in g.noreset]
                hd = r.choice(["always_latch" if alone else "always @*", "always @*" if not g.four and not g.plain else "always_latch"])
                if q < 0.4: items.append([f"{hd} if (!clk) {s.name} = {g.value(s.t, 3, c)};"])
                elif q < 0.7:
                    items.append([f"{hd} if (clk) {s.name} = {g.value(s.t, 3, c)};"]); s.src = frozenset("Pp")
                else:
                    s.src = frozenset("P"); en = g.new("en")
                    decl.append(f"logic {en} = 0;")
                    items.append([f"always_ff @({"posedge" if g.four or g.plain else "negedge"} clk) {en} <= {g.bit(2, c)};"])
                    c = Ctx([x for x in sigs if x.src <= frozenset("P")] or pr)
                    items.append([f"{hd} if ({en}) {s.name} = {g.value(s.t, 2, c)};"]); s.src = frozenset("PNpn")
                m["latch"] = True; sigs.append(s); continue
            if g.on("partial", 0.15):
                pr = [x for x, d in regs if d in "P" and isinstance(x.t, Vec)]
                if len(pr) >= 2:
                    a, x = r.sample(pr, 2)
                    s = Sig(g.new("h"), g.vec(), "P"); decl.append(f"{s.decl()} = {g.init(s.t)};")
                    items.append([f"{'always_comb' if g.four or g.plain else 'always @(' + a.name + ')'} {s.name} = {g.value(s.t, 2, Ctx([a, x]))};"]); sigs.append(s); continue
            if g.on("knots", 0.35): sigs += g.knot(sigs, decl, items); continue
            if not g.delay and g.on("writers", 0.3): sigs += g.writers(sigs, decl, items, latch_ok); continue
            g.pre = bus + "." if bus and g.p(0.3) else ""
            new, its = g.comb(m, sigs, k)
            for s in new: declare(s, ";")
            sigs += new; combs += its
        if top and not g.delay and g.on("many", 0.12): sigs.append(g.many(sigs, decl, items, latch_ok))
        if not g.delay and not g.four and not g.plain:
            if g.on("fields", 0.5): sigs.append(g.fields(m, sigs, decl, items))
            if g.on("choices", 0.7): sigs += g.choices(sigs, decl, items)
            if latch_ok and (top or g.known_faults) and g.on("forces", 0.6): sigs += g.forces(sigs, decl, items); m["latch"] = True   # they change at the edge itself
        if latch_ok and not g.delay and g.style["import"] > 0.5 and g.on("calls", 0.8):
            for i in range(r.randint(1, 3)): sigs += g.calls(sigs, decl, items); m["latch"] = True   # its variables change at the edge itself, like open latches
        if m.get("late"):
            for s in sigs:
                if s.name.startswith("l") and s.src & {"p", "n"}: s.src |= {"T"}
        # Join blocks that belong to different levels, so that whole blocks look like a loop.
        cb = [i for i, x in enumerate(combs) if x[0] == "comb"]
        while len(cb) > 1 and g.on("merge", 0.6):
            a, b = sorted(r.sample(cb, 2))
            combs[b] = ("comb", combs[a][1] + combs[b][1], None); combs[a] = None; cb.remove(a)
        for x in combs:
            if x and x[0] == "comb" and g.on("hoist", 0.4) and not any("tk" in l for l in x[1]):   # a function can't call a task
                f = g.new("do"); items.append([f"function automatic void {f}();"] + ["  " + l for l in x[1]] + ["endfunction"]); x = ("comb", [f"{f}();"], None)
            if x: items.append(g.block(*x))
        # Registers.
        left = list(regs); r.shuffle(left)
        for make in ck["make"]: make(Ctx([x for x in sigs if not x.src & {"p", "n"}]), Ctx([x for x in sigs if x.src <= frozenset("NDn")]))
        if "G" in doms:
            decl.append("logic gen_l = 0;"); decl.append("wire gclk;")
            c = Ctx(sigs); items.append([f"always_latch if (!clk) gen_l {'<=' if not g.four and g.p(0.3) else '='} {g.bit(2, c)};"]); items.append(["assign gclk = clk & gen_l;"])
        while left:
            s, dom = left.pop(); grp = [s]
            for o in list(left):
                if o[1] == dom and g.p(0.35): grp.append(o[0]); left.remove(o)
            # A latch that opens at the same edge changes in a race with the register.
            ok = [x for x in sigs if x.src <= frozenset("NDn")] if dom == "D" else [x for x in sigs if {"P": "p", "G": "p", "N": "n"}.get(dom, "-") not in x.src]
            c = Ctx(ok or grp, funcs=[f for f in m["funcs"] if all(x in ok for x in f["reads"])])
            edge = {"P": "posedge clk", "N": "posedge clk" if g.four else "negedge clk", "D": "posedge dclk", "G": "posedge gclk", "Q": g.edge2}[dom]
            if not g.four and dom in "PNDG": edge = f"{'negedge' if dom == 'N' or dom == 'D' and g.p(0.3) else 'posedge'} {r.choice(ck['P' if dom == 'N' else dom] or ['gclk'])}"
            kw = r.choice(["always_ff", "always_ff", "always"])
            rst = [f"{x.name} <= {g.delay}{start[x.name] if g.rst0 else g.init(x.t)};" for x in grp]
            reset = g.on("async", 0.7) and dom != "D"
            split = len(grp) == 1 and not reset and isinstance(s.t, (Ua, Pk, PkSt, St)) and g.on("pieces", 0.5)
            if split:   # each block writes its own piece
                t = s.t
                ps = [(f"{s.name}.{n}", x) for n, x in t.fields] if isinstance(t, St) else [(f"{s.name}[{t.at(i)}]", t.e) for i in range(t.n)]
                if not isinstance(t, St) and g.p(0.5):
                    v = g.new("g"); et = ps[0][1]; c2 = c.with_(loops=[(v, t.n)])
                    if dom in "PNG" and ck["all"] and g.p(0.7): a, n = r.choice(ck["all"]); edge = f"{edge.split()[0]} {a}[{v} % {n}]"   # each element has its own clock
                    items.append([f"for (genvar {v} = 0; {v} < {t.n}; {v}++) begin : {g.new('gb')}", f"  {kw} @({edge})"] + ["    " + l for l in [f"if ({g.bit(2, c2)}) {s.name}[{t.at(v)}] <= {g.delay}{g.value(et, 3, c2)};"]] + ["end"])
                else:
                    for n, x in ps: items.append([f"{kw} @({edge}) begin"] + ["  " + l for l in g.stmts([Sig(n, x)], "<=", c, 1)] + ["end"])
                continue
            if g.delay:   # Verilator mixes up the order of delayed stores to one signal
                body = [l for x in grp for l in (g.assign([x], "<=", c) if g.p(0.5) else [f"if ({g.bit(2, c)}) begin"] + ["  " + l for l in g.assign([x], "<=", c)] + ["end"])]
            else: body = g.stmts(grp, "<=", c, r.randint(1, 3), r.randint(1, 4))
            if ties and g.p(0.4): body = [f"if ({g.bit(1, Ctx(ties))}) begin"] + ["  " + l for l in body] + ["end"]   # perhaps it never runs
            if g.on("hoist", 0.4):   # a task that writes the registers of the module
                f = g.new("do"); items.append([f"task automatic {f}();"] + ["  " + l for l in body] + ["endtask"]); body = [f"{f}();"]
            if reset:
                sync = g.p(0.3)
                how, active = g.reset_of(m, decl, items) if not g.four else ("", "!rst_n")
                items.append([f"{kw} @({edge}{'' if sync or g.four else ' or ' + how}) begin", f"  if ({active}) begin"] + ["    " + l for l in rst] + ["  end else begin"] + ["    " + l for l in body] + ["  end", "end"])
            else: items.append([f"{kw} @({edge}) begin"] + ["  " + l for l in body] + ["end"])
        for s in waits: new = g.process(s, sigs); decl += [i[0] for i in new if len(i) == 1]; items += [i for i in new if len(i) > 1]
        for s in counts: items += g.assertion(s, sigs, top)
        if not g.four and not g.delay and g.on("reports", 0.7): g.reports(ck, sigs, decl, items)
        # Outputs: some are registers, some logic of everything not read yet.
        outs = []
        c = Ctx(sigs)
        for i in range(r.randint(2, 5) if g.size >= 1 else r.randint(0, 2)):
            t = g.type(); outs.append(Sig(f"o{i}", t, "PN")); items.append([f"assign o{i} = {g.value(t, 3, c)};"])
        rest = [s for s in sigs if s.kind not in ("in", "up") and packed(s.t)]
        outs.append(Sig("oh", Vec(32), "PN")); items.append(["assign oh = " + (" ^ ".join(f"32'({'^' if g.p(0.2) else ''}{s.name})" for s in rest) or "0") + ";"])
        if port:
            for i in items[-len(outs):]: i[0] = i[0].replace("assign o", "assign p.o", 1)
        m["ins"], m["outs"], m["port"] = ins, outs, None
        m["own"] = own; m["inner"] = [s for s in sigs if s.kind not in ("in", "up") and not s.name.startswith(("dut.", "t.", "$root"))]
        if any("t0)" in l for i in items for l in i[:1]): decl.append("logic t0 = 0;"); items.append(["always_ff @(posedge clk) t0 <= 1;" if g.four else "initial #1 t0 = 1;"])
        if bus and inside: decl.insert(0, f"i_{name} {bus}();"); g.modules.append([f"interface i_{name};"] + ["  " + x for x in inside] + ["endinterface"])
        # The same calls with constant arguments are worked out at build time.
        for f, t in pure:
            n = g.new("K"); vs = []
            for x in f["args"]: v = g.new("kv"); w = g.init(x); vs.append((v, w)); consts.append(f"{x.decl()} {v} = {w};")
            consts.append(f"localparam {f['ret'].decl()} {n} = {f['name']}({', '.join(w for _, w in vs)});")
            if not g.four: consts.append(f"initial #1 if ({n} !== {f['name']}({', '.join(v for v, _ in vs)})) $display(\"CONST %m.{n}\");")
        fn = [i for i in items if i[0].startswith(("function", "task"))] + [consts]; rest = [i for i in items if not i[0].startswith(("function", "task"))]
        r.shuffle(rest)
        L = [f"module {name} #({', '.join(params)}) (input logic clk, input logic rst_n, input logic clk2,"]
        if port:
            m["port"] = f"p_{name}"
            for s in ins: s.name = s.name[2:]
            q = ["  " + s.decl() + ";" for s in ins + outs]; mp = g.p(0.6)
            if mp: q.append("  modport mp(" + ", ".join([f"input {s.name}" for s in ins] + [f"output {s.name}" for s in outs]) + ");")
            # Widths that follow W need the parameter there too.
            g.modules.append([f"interface p_{name} #(parameter int W = {g.W});"] + q + ["endinterface"])
            L += [f"  p_{name}{'.mp' if mp else ''} p);"]
        else: L += ["  " + ", ".join(f"input {s.decl()}" for s in ins) + ",", "  " + ", ".join(f"output {s.decl()}" for s in outs) + ");"]
        for d in decl: L.append("  " + d)
        for i in fn + rest: L += ["  " + l for l in i]
        g.modules.append(L + ["endmodule"]); return m

    def instance(g, ch, sigs, decl, items, m, doms):
        # A module with processes that wait gets nothing that such a process writes, because it may read that at the same time.
        r = g.r; u = g.new("u"); c = Ctx([s for s in sigs if not s.src & ({"p", "n", "T"} if ch.get("late") else {"p", "n"})]); ps = []; src = ("PNpn" if ch.get("latch") else "PN") + ("T" if ch.get("late") else "")
        m["latch"] = m.get("latch") or ch.get("latch"); m["late"] = m.get("late") or ch.get("late"); ps = []; new = []
        saved = g.modparams, g.maskparams
        if g.p(0.4) and not ch["port"]: ps.append(f".W({ch['W'] + r.randint(0, 9)})")
        if ch["params"] and g.p(0.6): ps.append(f".P0({g.const(ch['params'][0][1])})")
        if ch["masks"] and g.p(0.6): ps.append(f".M0({ch['masks'][0][1]}'b" + "".join(r.choice("01?") for _ in range(ch["masks"][0][1])) + ")")
        # An inverted clock behind a gated or inverted one may count an edge at time 0. The standard leaves that open.
        ck = m["clocks"]; slow = False
        clk = r.choice(ck["G"]) if "G" in doms and not ch.get("inverts") and g.p(0.4) else "clk" if ch.get("inverts") else r.choice(ck["P"])
        if g.on("derived", 0.5) and not g.delay:
            if "D" in doms and not ch.get("latch") and not ch.get("up") and g.p(0.5):   # it changes with registers on dclk
                clk = r.choice(ck["D"]); slow = True; src = src.replace("P", "") + "D"; c = Ctx([s for s in sigs if s.src <= frozenset("NDn")])
            elif not ch.get("inverts") and not ch.get("low"):
                clk = "nclk"; m["inverts"] = True
                if not m.get("nclk"): m["nclk"] = True; decl.append("logic nclk = 1;"); items.append(["always @(clk) nclk = ~clk;"])
        m["up"] = m.get("up") or ch.get("up")
        m["inverts"] = m.get("inverts") or ch.get("inverts"); m["low"] = m.get("low") or ch.get("low")
        tie = lambda x, v="1'b0": v if g.on("tied", 0.25) else x
        # A clock that never ticks, but not where an inverted copy of it would start with an edge.
        con = [f".clk({clk if ch.get('inverts') else tie(clk)})", ".rst_n(rs)" if m.get("rs") and not slow and g.p(0.5) else f".rst_n({tie('rst_n', r.choice([chr(49) + chr(39) + 'b1', chr(49) + chr(39) + 'b0']))})", f".clk2({tie('clk2')})"]
        if ch["port"]:
            b = g.new("b"); decl.append(f"{ch['port']} {b}();"); con.append(f".p({b})")
            for s in ch["ins"]: items.append([f"assign {b}.{s.name} = {g.actual(s.t, c)};"])
            new += [Sig(f"{b}.{s.name}", s.t, src) for s in ch["outs"]]
        flat = lambda s: packed(s.t) and not isinstance(s.t, En) and not (isinstance(s.t, Vec) and s.t.param)
        if not ch["port"] and not ps and g.on("instarr", 0.7) and all(flat(s) for s in ch["ins"] + ch["outs"]) and sum(s.t.w for s in ch["ins"] + ch["outs"]) < 400:
            k = r.randint(2, 4)
            for s in ch["ins"]:
                e = g.expr(2, c)[0]; w = s.t.w * (1 if g.p(0.3) else k)
                con.append(f".{s.name}({w}'({e}))")
            for s in ch["outs"]:
                n = Sig(g.new("q"), Vec(s.t.w * k), src); decl.append(n.decl() + ";"); new.append(n); con.append(f".{s.name}({n.name})")
            items.append([f"{ch['name']} {u} {r.choice([f'[{k}]', f'[{k-1}:0]', f'[0:{k-1}]', f'[{k+2}:3]'])} (" + ", ".join(con) + ");"])
            return new
        for s in [] if ch["port"] else ch["ins"]:
            if isinstance(s.t, Ua) and g.on("bounds", 0.6):   # elements pair up from left to right, whatever their numbers are
                n = Sig(g.new("q"), g.rebound(s.t), src); decl.append(n.decl() + ";"); items.append([f"assign {n.name} = {g.value(n.t, 2, c)};"]); con.append(f".{s.name}({n.name})")
            else: con.append(f".{s.name}({g.actual(s.t, c)})")
        for s in [] if ch["port"] else ch["outs"]:
            t = s.t
            if isinstance(t, Vec) and not isinstance(t, En) and g.p(0.25):   # another width or sign
                t = g.vec()
                if isinstance(t, En): t = Vec(t.w, t.signed)
            if isinstance(t, Ua) and g.on("bounds", 0.6): t = g.rebound(t)
            if isinstance(t, Vec) and not t.param and not isinstance(t, En) and t.w > 1 and g.on("joined", 0.4):   # two wires, or a part of one
                if g.p(0.5):
                    k = r.randint(1, t.w - 1); hi, lo = Sig(g.new("q"), Vec(t.w - k), src), Sig(g.new("q"), Vec(k), src)
                    for n in (hi, lo): decl.append(n.decl() + ";"); new.append(n)
                    con.append(f".{s.name}({{{hi.name}, {lo.name}}})")
                else:
                    a, b = r.randint(0, 9), r.randint(1, 9); n = Sig(g.new("q"), g.ranged(Vec(t.w + a + b)), src); decl.append(n.decl() + ";"); new.append(n)
                    q = n.t; items.append([f"assign {n.name}{q.part(q.w - 1, a + t.w)} = {g.expr(2, c)[0]};"])
                    if a: items.append([f"assign {n.name}{q.part(a - 1, 0)} = {g.expr(2, c)[0]};"])
                    con.append(f".{s.name}({n.name}{q.part(a + t.w - 1, a)})")
                continue
            n = Sig(g.new("q"), t, src); decl.append(n.decl() + ";"); new.append(n)
            con.append(f".{s.name}({n.name})")
        if g.on("hier", 0.7):   # signals and functions inside the instance
            way = r.choice(["", "", "dut.", "t.dut.", "$root.t.dut."]) if m["name"] == "dut" else ""
            inner = [s for s in ch["inner"] if not (isinstance(s.t, Vec) and s.t.param)]
            for s in r.sample(inner, min(len(inner), r.randint(1, 3))): new.append(Sig(f"{way}{u}.{s.name}", s.t, src))
            fs = [f for f in ch["own"] if not f["reads"]]
            if fs and g.p(0.5): f = r.choice(fs); m["funcs"].append(dict(f, name=f"{way}{u}.{f['name']}"))
        if not g.four: items += g.tied_writes(u + ".", ch)
        r.shuffle(con)
        items.append([f"{ch['name']}{' #(' + ', '.join(ps) + ')' if ps else ''} {u} ("] + ["  " + x + "," for x in con[:-1]] + ["  " + con[-1] + ");"])
        return new

    # ---- what never changes, or only once
    def tied(g, decl, items):
        """Signals that keep one value unless another module writes them."""
        r = g.r; new = []
        for _ in range(r.randint(1, 5)):
            t = Vec(1) if g.p(0.3) else g.ptype() if g.four or g.p(0.6) else g.type(True); s = Sig(g.new("k"), t, kind="tie"); v = g.init(t); new.append(s)
            k = r.choice(["never", "never", "wire", "itself", "same", "off"]); s.free = k == "never"
            if k == "wire": decl.append(f"{s.decl()};"); items.append([r.choice([f"assign {s.name} = {v};", f"always_comb {s.name} = {v};"])]); continue
            if g.unset(t): decl.append(f"{s.decl()};"); v = g.zero(t)
            else: decl.append(f"{s.decl()} = {v};")
            if k == "itself": items.append([f"always_ff @(posedge clk) {s.name} <= {s.name};"])
            elif k == "same": items.append([f"always_ff @(posedge clk or negedge rst_n) if (!rst_n) {s.name} <= {v}; else {s.name} <= {r.choice([v, s.name])};" if not g.four else f"always_ff @(posedge clk) {s.name} <= {v};"])
            elif k == "off":
                e = g.new("k"); decl.append(f"logic {e}{r.choice(['', ' = 0'])};" if not g.four else f"logic {e} = 0;"); q = Sig(e, Vec(1), kind="tie"); q.free = True; new.append(q)
                items.append([f"always_ff @(posedge clk) if ({e}) {s.name} <= {g.init(t)};"])
        return new

    def unset(g, t):
        """Whether to declare a register without a start value. Two-state models start it with 0."""
        t = t.e if isinstance(t, Ua) else t
        return isinstance(t, Vec) and not isinstance(t, En) and not g.four and g.on("tied", 0.8)

    def zero(g, t):
        if isinstance(t, Ua): return "'{" + ", ".join([g.zero(t.e)] * t.n) + "}" if holds_enum(t.e) else "'{default:'0}"
        return f"{t.word}'({t.w}'d0)" if isinstance(t, En) else "'0"

    def actual(g, t, c):
        """An input of an instance: a constant, a value with some constant bits, or any value."""
        if g.on("tied", 0.35): return g.init(t)
        v = g.value(t, 2, c)
        if g.on("tied", 0.2) and isinstance(t, Vec) and not isinstance(t, En) and not t.param and t.w > 1:
            n = g.r.randint(1, t.w - 1); q = g.r.random()
            return f"{{{n}'({v}), {g.const(t.w - n)}}}" if q < 0.4 else f"{{{g.const(t.w - n)}, {n}'({v})}}" if q < 0.8 else f"({v}) & {g.const(t.w)}"
        return v

    # ---- signals in pieces: loops that aren't any, and registers with several writers
    def pieces(g, n, t, deep=0.3):
        """Places of n that together are all of it, as (place, type, whether bits of it can be selected)."""
        r = g.r
        if isinstance(t, (Ua, Pk, PkSt)): out = [(f"{n}[{t.at(i)}]", t.e, True) for i in range(t.n)]
        elif isinstance(t, (St, Us)): out = [(f"{n}.{f}", x, True) for f, x in t.fields]
        elif isinstance(t, Vec) and not isinstance(t, En) and not t.param and not t.word and t.w > 1:
            cuts = sorted(r.sample(range(1, t.w), min(t.w - 1, r.randint(1, 5)))); out = []
            for lo, hi in zip([0] + cuts, cuts + [t.w]): out.append((f"{n}[{t.at(lo)}]", Vec(1), False) if hi - lo == 1 else (n + t.part(hi - 1, lo), Vec(hi - lo), False))
        else: return [(n, t, True)]
        return [y for x in out for y in (g.pieces(*x[:2], 0) if x[2] and len(out) < 9 and g.p(deep) else [x])]

    def container(g):
        """A type with a few pieces."""
        while True:
            t = g.type()
            if 2 <= len(g.pieces("x", t, 0)) <= 40: return t

    def copy(g, x, decl, items):
        """Another signal that always equals x, by a way that hides which bits belong together."""
        r = g.r; t = x.t; y = Sig(g.new("y"), t, x.src); decl.append(f"{y.decl()};"); n, m = x.name, y.name; z = g.new("y"); i = g.new("i")
        k = r.choice(["plain", "loop"] + ["invert", "pack", "swap", "module", "function", "choose", "bits"] * packed(t)); w = getattr(t, "w", 0)
        if k == "loop" and isinstance(t, (Ua, Pk, PkSt)):
            q = f"{i}{f' + {t.off}' if t.off else ''}"
            if g.p(0.5): items.append([f"always_comb for (int {i} = 0; {i} < {t.n}; {i}++) {m}[{q}] = {n}[{q}];"])
            else: items.append([f"for (genvar {i} = 0; {i} < {t.n}; {i}++) begin : {g.new('gb')}", f"  assign {m}[{q}] = {n}[{q}];", "end"])
        elif k == "invert": decl.append(f"logic [{w-1}:0] {z};"); items += [[f"assign {z} = ~{n};"], [f"assign {m} = ~{z};"]]
        elif k == "pack":
            a, b = r.randint(1, 40), r.randint(0, 9); decl.append(f"logic [{w+a+b-1}:0] {z};")
            items += [[f"assign {z} = {{{g.const(a)}, {n}{', ' + g.const(b) if b else ''}}};"], [f"assign {m} = {z}[{b} +: {w}];"]]
        elif k == "swap": decl.append(f"logic [{w-1}:0] {z};"); items += [[f"assign {z} = {{<<{{{n}}}}};"], [f"assign {m} = {{<<{{{z}}}}};"]]
        elif k == "module":
            g.relay()
            items.append([f"relay #({w}) {g.new('u')}(.i({n}), .o({m}));"])
        elif k == "function": items += [[f"function automatic logic [{w-1}:0] {z}(input logic [{w-1}:0] a);", f"  for (int i = 0; i < {w}; i++) {z}[i] = a[{w-1} - i];", "endfunction"], [f"assign {m} = {{<<{{{z}({n})}}}};"]]
        elif k == "choose": items.append([f"assign {m} = clk2 ? {n} : {n};"])
        elif k == "bits":
            decl.append(f"logic [{w-1}:0] {z}, {z}_;"); items += [[f"assign {z} = {n};"], [f"always_comb for (int {i} = 0; {i} < {w}; {i}++) {z}_[{i}] = {z}[{i}];"], [f"assign {m} = {z}_;"]]
        else: items.append([f"assign {m} = {n};"])
        return y

    def knot(g, sigs, decl, items):
        """A signal whose pieces follow from each other, although no bit follows from itself."""
        r = g.r
        if g.p(0.2):   # a ring that is open at one place, which changes
            n = r.randint(2, 12); e, go, a = g.new("y"), g.new("y"), g.new("y"); c = Ctx(sigs); t = r.choice([Vec(n), Ua(n, Vec(r.choice([1, 5, 33]))), Pk(n, 4)]); w = 1 if isinstance(t, Vec) else t.e.w; s = Sig(g.new("x"), t)
            decl += [f"logic [{n-1}:0] {e}, {go};", f"logic [{w-1}:0] {a};", f"{s.decl()};"]
            items += [[f"assign {e} = {n}'(1) << ({g.expr(2, c)[0]} % {n});"], [f"assign {go} = {g.value(Vec(n), 2, c)};"], [f"assign {a} = {g.value(Vec(w), 2, c)};"]]
            s.src = frozenset().union(*[x.src for x in c.read.values()]); y = g.copy(s, decl, items) if g.p(0.6) else s; i = g.new("i"); j = f"({i} + 1) % {n}"
            v = f"{e}[{i}] ? {a} : {go}[{i}] ? {y.name}[{i}] : '0"
            if y is not s and g.p(0.4): items.append([f"always_comb for (int {i} = 0; {i} < {n}; {i}++) {s.name}[{j}] = {v};"])
            else: items.append([f"for (genvar {i} = 0; {i} < {n}; {i}++) begin : {g.new('gb')}", f"  assign {s.name}[{j}] = {v};", "end"])
            return [s, y] if y is not s else [s]
        t = g.container(); x = Sig(g.new("x"), t); decl.append(f"{x.decl()};"); ps = g.pieces("", t); r.shuffle(ps)
        copies = [g.copy(x, decl, items) for _ in range(r.randint(0, 3))]; done = []; src = frozenset(); block = []; some = r.sample(sigs, min(len(sigs), 5))
        for q, pt, whole in ps:
            c = Ctx(some + r.sample(done, min(len(done), 5)) * 2); v = g.value(pt, r.choice([1, 2, 2, 3]), c); src |= frozenset().union(*[z.src for z in c.read.values()])
            # One block may write several pieces if it reads them only through a copy.
            if copies and not any(f"{x.name}{b}" in v for b in (".", "[")) and g.p(0.5): block.append(f"{x.name}{q} = {v};")
            else: items.append([f"assign {x.name}{q} = {v};"])
            if block and g.p(0.3): items.append(["always_comb begin"] + ["  " + l for l in block] + ["end"]); block = []
            y = r.choice(copies + [x])
            if whole: done.append(Sig(y.name + q, pt, src))
            else: z = Sig(g.new("y"), pt, src); decl.append(f"{z.decl()};"); items.append([f"assign {z.name} = {y.name}{q};"]); done.append(z)
        if block: items.append(["always_comb begin"] + ["  " + l for l in block] + ["end"])
        new = [x] + copies
        for y in new: y.src = src
        if not packed(t): new.append(g.folded(x, decl, items))
        return new

    def folded(g, x, decl, items):
        """All pieces of x in one word."""
        z = Sig(g.new("y"), Vec(32), x.src); ps = [p for p in g.pieces(x.name, x.t, 0) if packed(p[1])]
        decl.append(f"{z.decl()};"); items.append([f"assign {z.name} = {' ^ '.join(chr(51) + chr(50) + chr(39) + '(' + p[0] + ')' for p in ps) or chr(48)};"]); return z

    def writers(g, sigs, decl, items, latch_ok):
        """A register that several processes write: each its own pieces, at different edges, or in turns."""
        r = g.r; at = lambda d: Ctx([x for x in sigs if {"P": "p", "N": "n"}.get(d, "-") not in x.src]); edges = {"P": "posedge clk", "N": "negedge clk", "Q": g.edge2}
        k = r.choice(["pieces", "pieces", "edges", "turns"] + ["latch"] * latch_ok)
        if k == "latch":
            t = g.type(); s = Sig(g.new("l"), t, "Nn"); decl.append(f"{s.decl()} = {g.init(t)};"); items.append([f"{r.choice(['always_latch', 'always @*'])} if (!clk) {s.name} <= {g.value(t, 2, Ctx(sigs))};"]); return [s]
        if k in ("edges", "turns"):
            t = g.type(); s = Sig(g.new("w"), t, "PN" if k == "edges" else "P"); decl.append(f"{s.decl()} = {g.init(t)};"); e = g.bit(2, at("P"))
            a, b = (("P", e), ("N", g.bit(2, at("N")))) if k == "edges" else (("P", e), ("P", f"!({e})"))
            for d, q in (a, b): items.append([f"always @({edges[d]}) if ({q}) begin"] + ["  " + l for l in g.stmts([s], "<=", at(d), 1)] + ["end"])
            return [s]
        t = g.container(); s = Sig(g.new("w"), t); src = set(); ps = g.pieces(s.name, t); blocks = {}; decl.append(f"{s.decl()};")
        for q, pt, whole in ps:
            d = r.choice(["P", "P", "N", "logic"] + ["Q"] * g.use2 + ["low", "high"] * latch_ok)
            if d in edges:
                c = at(d); l = f"{f'if ({g.bit(1, c)}) ' if g.p(0.5) else ''}{q} <= {g.value(pt, 2, c)};"; src |= {d}
                blocks.setdefault((d, r.randrange(3)), []).append(l); continue
            c = Ctx(sigs); v = g.value(pt, 2, c)
            if d == "logic": items.append([f"assign {q} = {v};"]); src |= frozenset().union(*[x.src for x in c.read.values()])
            else: items.append([f"always_latch if ({'!' if d == 'low' else ''}clk) {q} {r.choice(['=', '<='])} {v};"]); src |= set("Nn" if d == "low" else "Pp")
        for (d, _), b in blocks.items(): items.append([f"always_ff @({edges[d]}) begin"] + ["  " + l for l in b] + ["end"])
        s.src = frozenset(src)
        return [s] if packed(t) else [s, g.folded(s, decl, items)]

    def many(g, sigs, decl, items, latch_ok):
        """Over 32 KB of registers. A commit in VeloSim then copies only the blocks that differ."""
        gate = f"  logic l, e;\n  if (N % 7 == 3) begin always_latch if (!clk) l <= d[N % 64] ^ d[(N * 5) % 64]; always_comb e {g.r.choice(['=', '<='])} l; assign ck = clk && e; end\n  else assign ck = clk;" if latch_ok else "  assign ck = clk;"
        g.modules.append(["module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);", "  logic [4095:0] wide = 0; logic ck; logic [63:0] a = 0, b = 0, c = 0, e_ = 0; logic [2:0] f = 0;", *gate.split("\n"),
                          "  always_ff @(posedge ck) begin a <= a + d; b <= a ^ {b[62:0], b[63]}; end", "  always_ff @(posedge clk) begin f[0] <= d[N % 64]; if (d[5:0] == 6'(N)) begin e_ <= d; wide <= {wide[4031:0], d}; end end",
                          "  always_ff @(posedge clk) begin f[1] <= f[0] ^ d[1]; if (d[N % 60 +: 3] == 0) c <= c ^ d; end", "  always_ff @(negedge clk) f[2] <= f[1];",
                          "  assign q = a ^ {b[31:0], b[63:32]} ^ c ^ e_ ^ wide[4095:4032] ^ wide[127:64] ^ 64'(f);", "endmodule"])
        s = Sig(g.new("m"), Vec(64), "PN"); d = g.new("m"); n = g.r.choice([66, 70, 90]); c = Ctx([x for x in sigs if "p" not in x.src and "n" not in x.src])
        decl += [f"logic [63:0] {d}, {d}q [{n}];", f"{s.decl()};"]
        items += [[f"assign {d} = {g.value(Vec(64), 1, c)} ^ {{57'h0, t.cyc[6:0]}};"], [f"for (genvar i = 0; i < {n}; i++) begin : {g.new('gb')}", f"  bank #(i) u(.clk, .d({d} * 64'(2 * i + 1)), .q({d}q[i]));", "end"],
                  ["always_comb begin", f"  {s.name} = 0;", f"  foreach ({d}q[i]) {s.name} = {{{s.name}[62:0], {s.name}[63]}} ^ {d}q[i];", "end"]]
        return s

    def places(g, n, t):
        """Parts of the variable n that one statement can write, with their types."""
        out = [(n, t)]
        if isinstance(t, (Ua, Pk, PkSt)): i = g.r.randrange(t.n); out += g.places(f"{n}[{t.at(i)}]", t.e)
        elif isinstance(t, (St, Us)): f, x = g.r.choice(t.fields); out += g.places(f"{n}.{f}", x)
        elif isinstance(t, Vec) and not isinstance(t, En) and not t.param and not t.word and t.w > 1:
            lo = g.r.randrange(t.w); hi = g.r.randrange(lo, t.w)
            out += [(f"{n}[{t.at(lo)}]", Vec(1)), (n + t.part(hi, lo), Vec(hi - lo + 1))]
        return out

    def split(g, n, t):
        """Parts of the variable n that don't overlap, so that several blocks can write them at the same time."""
        if isinstance(t, (Ua, Pk, PkSt)): out = [(f"{n}[{t.at(i)}]", t.e) for i in range(t.n)]
        elif isinstance(t, St): out = [(f"{n}.{f}", x) for f, x in t.fields]
        elif isinstance(t, Vec) and not isinstance(t, En) and not t.param and not t.word and t.w > 1:
            c = g.r.randrange(1, t.w); out = [(n + t.part(t.w - 1, c), Vec(t.w - c)), (n + t.part(c - 1, 0), Vec(c))]
        else: return [(n, t)]
        return [y for x in out for y in (g.split(*x) if len(out) < 9 and g.p(0.3) and not isinstance(t, Vec) else [x])]   # a part of a part is illegal

    def starts(g, path, ch):
        """Initial blocks that never wait. They write signals that nothing else writes at time 0, some of them one signal in parts."""
        r = g.r; blocks = [[] for _ in range(r.randint(1, 6))]
        for s in ch.get("ties", []):
            if not s.free or getattr(s, "started", path and not packed(s.t) and g.p(0.3)) or isinstance(s.t, Vec) and s.t.param or not g.p(0.6): continue
            if not path: s.started = True
            n = path + s.name; k = r.random()
            if isinstance(s.t, Ua) and k < 0.3: v = g.new("i"); r.choice(blocks).extend([f"for (int {v} = 0; {v} < {s.t.n}; {v}++)", f"  {n}[{v}{f' + {s.t.off}' if s.t.off else ''}] = {g.init(s.t.e)};"])
            elif k < 0.75:
                for q, t in g.split(n, s.t):
                    if g.p(0.8): r.choice(blocks).append(f"{q} {r.choice(['=', '=', '=', '<='])} {g.init(t)};")
            else:   # what the block has written itself can be read again
                L = [f"{n} = {g.init(s.t)};"]
                for q, t in g.places(n, s.t)[1:]: L.append(f"{q} = {q} {r.choice(['+', '^'])} {g.const(t.w)};" if isinstance(t, Vec) and not isinstance(t, En) else f"{q} = {g.init(t)};")
                r.choice(blocks).extend(L)
        return [["initial begin"] + ["  " + l for l in b] + ["end"] for b in blocks if b]

    def tied_writes(g, path, ch):
        """Initial blocks that write signals that nothing else writes. With a path they are outside of the module ch.
        They write at times when nothing else happens: clocks have a period of 10 or 13, and one of the test benches
        prints at 8 and 13 of 13. Blocks inside and outside use different times, and so do two blocks for one signal."""
        r = g.r; out = []; blocks = []
        for s in ch.get("ties", []):
            if not s.free or not g.p(0.45) or isinstance(s.t, Vec) and s.t.param: continue
            at = r.sample([x for x in range(4 if path else 14, 500, 20) if x % 13 in (1, 3, 4, 12)], r.choice([1, 2, 2, 3, 4])); n = path + s.name
            if path and packed(s.t) and (ch["name"] == "dut" or g.known_faults) and g.p(0.2):   # Verilator 5.050 sometimes forces the signal in other instances of the module too
                at.sort(); blocks.append([(at[0], [f"force {n} = {g.init(s.t)};"])] + ([(at[1], [f"release {n};"])] if len(at) > 1 else [])); continue
            writes = []
            for x in at:
                L = []
                for _ in range(r.choice([1, 1, 2, 3])):
                    q, t = r.choice(g.places(n, s.t)); k = r.random()
                    if isinstance(s.t, Ua) and k < 0.25: v = g.new("i"); L += [f"for (int {v} = 0; {v} < {s.t.n}; {v}++)" + (f" if ({v} & 1)" if g.p(0.4) else ""), f"  {n}[{v}{f' + {s.t.off}' if s.t.off else ''}] = {g.init(s.t.e)};"]
                    elif isinstance(t, Vec) and not isinstance(t, En) and k < 0.45: L.append(f"{q} = {q} {r.choice(['+', '^', '-'])} {g.const(t.w)};")
                    else: L.append(f"{q} {'<=' if len(at) == 1 and g.p(0.3) else '='} {g.init(t)};")
                if any("<=" in l and "for" not in l for l in L): L = [l.replace(" = ", " <= ", 1) for l in L if "for" not in l and not l.startswith("  ")] or [f"{n} = {g.init(s.t)};"]
                writes.append((x, L))
            k = r.randint(1, len(writes)) if g.p(0.5) else len(writes)   # one block, or two that write the same signal
            blocks += [sorted(b, key=lambda w: w[0]) for b in (writes[:k], writes[k:]) if b]
        while len(blocks) > 1 and g.p(0.4):   # one block that writes several signals
            a, b = blocks.pop(), blocks.pop(); blocks.insert(0, sorted(a + b, key=lambda w: w[0]))
        for b in blocks:
            L = ["initial begin"]; now = 0
            for x, w in b: L += ([f"  #{x - now};"] if x != now else []) + ["  " + l for l in w]; now = x
            out.append(L + ["end"])
        return out + (g.starts(path, ch) if g.p(0.8) else [])

    def rebound(g, t):
        """The same array type with other bounds."""
        x = Ua(t.n, t.e); x.off, x.asc, x.short = g.r.choice([0, 1, 2, 5]), g.p(0.5), g.p(0.5); return x

    # ---- text, containers, processes and assertions
    def text_function(g):
        """A function that writes its arguments as text and returns a number for it."""
        r = g.r; f = {"name": g.new("tx"), "args": [], "ret": INT, "reads": []}; fmt = []; vals = []
        for i in range(r.randint(1, 3)):
            t = g.ptype(); n = f"a{i}"; f["args"].append(t); q = r.random()
            if isinstance(t, En) and q < 0.4: fmt.append("%s"); vals.append(f"{n}.name()")
            elif q < 0.6 and not isinstance(t, (St, Un, PkSt)): fmt.append(r.choice(["%0d", "%d", "%h", "%0h", "%b", "%0b", "%o", "%5d", "%08h", "%x"])); vals.append(n)
            else: fmt.append(r.choice(["%p", "%0p"]) if g.p(0.4) else "%h"); vals.append(n)
        L = [f"function automatic int {f['name']}(" + ", ".join(f"input {t.decl()} a{i}" for i, t in enumerate(f["args"])) + ");", "  string s, u;", "  int h = 7;",
             f"  s = $sformatf(\"{r.choice([' ', ':', '<']).join(fmt)}\", {', '.join(vals)});"]
        L += [r.choice(["", "  s = s.toupper();", "  s = {s, \"-\", s};", "  s = {2{s}};", "  if (s.len() > 3) s = s.substr(1, s.len() - 2);", "  s.putc(0, \"z\");", "  u.itoa(s.len()); s = {u, s};",
                        "  u = s; if (u == s) s = {u, \"!\"};", "  if (s < \"5\") s = {s, \"<\"};", "  h = s.atoi();", "  h = s.atohex();", "  case (s) \"0\", \"1\": h = 3; default: h = 9; endcase"]) for _ in range(r.randint(1, 3))]
        L += [r.choice(["  foreach (s[i]) h = h * 31 + s[i];", "  for (int i = 0; i < s.len(); i++) h = h * 31 + int'(s.getc(i));"]), *(["  h = h ^ c_text(s);"] if g.style["import"] > 0.5 else []), "  return h;", "endfunction"]
        return f, [l for l in L if l]

    def container_function(g):
        """A function that fills a queue, a dynamic array or an associative array and reads it again."""
        r = g.r; t = g.vec(); rt = g.vec(); f = {"name": g.new("co"), "args": [t, Vec(8), t], "ret": rt, "reads": []}
        et = t.decl(); L = [f"function automatic {rt.decl()} {f['name']}(input {et} a0, input logic [7:0] a1, input {et} a2);"]
        k = r.choice(["queue", "queue", "dynamic", "assoc", "text"]); cast = lambda e: f"{rt.decl()}'({e})" if rt.word else e
        put = lambda: r.choice(["a0", "a2", g.expr(1, Ctx([], locals_=[("a0", t), ("a1", Vec(8)), ("a2", t)]))[0]])
        val = lambda e: e if e in ("a0", "a2") else f"{t.word or t.w}'({e})"   # Verilator 5.050 calculates what it adds to a queue with too few bits
        if k == "queue":
            L += [f"  {et} q[$];", f"  {rt.decl()} z = {g.init(rt)};", "  for (int i = 0; i < int'(a1[2:0]) + 1; i++) begin", f"    q.push_{r.choice(['back', 'front'])}({val(put())});", f"    if (a1[i]) q.push_back({val(put())});", "  end"]
            L += [r.choice([f"  void'(q.pop_{r.choice(['back', 'front'])}());", "  q.insert(1, a2);", "  q.delete(0);", "  if (q.size() > 2) q = q[1:$];", "  q = {q, a0};", "  q.reverse();", "  if (q.size() > 3) q = q[0:$-1];", f"  q[0] = {val(put())};"]) for _ in range(r.randint(1, 4))]
            L += [f"  foreach (q[i]) z = {cast('(z << 1) ^ q[i] ^ i')};", f"  z = {cast('z ^ q.size()')};"]
        elif k == "dynamic":
            L += [f"  {et} d[];", f"  {rt.decl()} z = {g.init(rt)};", "  d = new[int'(a1[3:0]) + 2];", f"  foreach (d[i]) d[i] = {val(put())};", "  d[a1[3:0]] = a2;"]
            if g.p(0.5): L.append("  d = new[d.size() + 3](d);" if g.p(0.5) else "  d = new[2](d);")
            if g.style["import"] > 0.5: L += ["  begin", f"    int e[5], o[{r.choice(['5', '2:6', '7:3'])}];", "    foreach (e[i]) e[i] = i * 3 + int'(a1);", "    c_reverse(e, o);", f"    foreach (o[i]) z = {cast('(z << 1) ^ o[i]')};", "  end"]
            L += [f"  foreach (d[i]) z = {cast('(z << 1) ^ d[i]')};", f"  z = {cast('z ^ d.size()')};"]
        else:
            key = "string" if k == "text" else r.choice(["int", "logic [7:0]", "byte"]); K = (lambda e: f"$sformatf(\"k%0d\", {e})") if k == "text" else (lambda e: e)
            L += [f"  {et} m[{key}];", f"  {key} k;", f"  {rt.decl()} z = {g.init(rt)};", f"  for (int i = 0; i < 6; i++) m[{K('(i * 37 + a1) % 50')}] = {val(put())};", f"  if (m.exists({K('a1 % 50')})) m.delete({K('a1 % 50')});", f"  m[{K('7')}] = a2;"]
            if g.p(0.5): L += ["  if (m.first(k)) do", f"    z = {cast('(z << 1) ^ m[k]')};", "  while (m.next(k));"]
            else: L += [f"  foreach (m[i]) z = {cast('(z << 1) ^ m[i]')};"]
            L += [f"  z = {cast('z ^ m.num()')};"]
        return f, L + ["  return z;", "endfunction"]

    def clocks(g, m, doms, decl, items, latch_ok):
        """Names for the clocks of a module. P: always ticks with clk. G: sometimes. D: divided. all: vectors of P and G clocks.
        They are only logic of clk (and of div for D), so all registers on them read what was there before the edge."""
        r = g.r; ck = {"P": ["clk"], "G": ["gclk"] if "G" in doms else [], "D": ["dclk"] if "D" in doms else [], "all": [], "data": [], "make": []}
        if g.four or not g.on("clocks", 0.8): return ck
        m["low"] = True   # must not get a clock that is 1 at time 0
        relay = lambda n, a, b: (g.relay(), items.append([f"relay #({n}) {g.new('u')}(.i({a}), .o({b}));"]))
        def same(n):
            k = r.choice(["assign", "comb", "relay", "function", "and"]); w = g.new("ck"); decl.append(f"logic {w};")
            if k == "relay": relay(1, n, w)
            elif k == "function": f = g.new("cf"); items.extend([[f"function automatic logic {f}(input logic a); return a; endfunction"], [f"assign {w} = {f}({n});"]])
            else: items.append([{"assign": f"assign {w} = {n};", "comb": f"always_comb {w} = {n};", "and": f"assign {w} = {n} & 1'b1;"}[k]])
            return w
        def gate(n, dom="P", kinds=("latch", "falling", "or")):
            """A clock that ticks with n if a condition holds. The condition changes only while the output can't."""
            k = r.choice(kinds); w, e = g.new("ck"), g.new("e"); decl.append(f"logic {w}, {e} = 0;"); at = 1 if dom == "D" else 0
            if k == "or": items.append([f"assign {w} = {n} | {e};"]); ck["make"].append(lambda *c: items.append([f"always_latch if ({n}) {e} = {g.bit(2, c[at])};"]))
            else:
                items.append([f"assign {w} = {r.choice([f'{n} & {e}', f'{n} && {e}', f'{e} ? {n} : 1{chr(39)}b0'])};"])
                head = f"always_latch if (!{n})" if k == "latch" else f"always_ff @(negedge {n})"
                ck["make"].append(lambda *c: items.append([f"{head} {e} {'=' if k == 'latch' else '<='} {g.bit(2, c[at])};"]))
            return w
        for _ in range(r.randint(1, 3)): ck["P"].append(same(r.choice(ck["P"])))
        if "G" in doms:
            low = ["gclk"]   # they are 0 while clk is 0
            for _ in range(r.randint(1, 3)): low.append(gate(r.choice(ck["P"] + low), kinds=("latch", "falling")))
            if g.p(0.4): ck["G"].append(gate(r.choice(ck["P"]), kinds=("or",)))
            if g.p(0.5): low.append(same(r.choice(low)))
            def choice(width):
                """A selection that changes at the falling edge, when all of its clocks are 0."""
                e = g.new("e"); decl.append(f"logic [{width-1}:0] {e} = 0;"); ck["make"].append(lambda *c: items.append([f"always_ff @(negedge clk) {e} <= {g.value(Vec(width), 2, c[0])};"])); return e
            if g.p(0.5): w = g.new("ck"); decl.append(f"logic {w};"); items.append([f"assign {w} = {choice(1)} ? {r.choice(ck['P'])} : {r.choice(low)};"]); low.append(w)
            n = r.choice([2, 4, 4, 8]); a = g.new("cv"); parts = [r.choice(ck["P"] + low * 2) for _ in range(n)]; k = r.random()
            if k < 0.35: decl.append(f"logic [{n-1}:0] {a};"); items.append([f"assign {a} = {{{', '.join(parts)}}};"])
            elif k < 0.7: decl.append(f"logic {a} [{n}];" if g.p(0.5) else f"logic [{n-1}:0] {a};"); items += [[f"assign {a}[{i}] = {x};"] for i, x in enumerate(parts)]
            else:
                e, i = g.new("e"), g.new("i"); decl.append(f"logic [{n-1}:0] {a}, {e} = 0;"); ck["make"].append(lambda *c: items.append([f"always_latch if (!clk) {e} = {g.value(Vec(n), 2, c[0])};"]))
                items.append([f"always_comb for (int {i} = 0; {i} < {n}; {i}++) {a}[{i}] = clk & {e}[{i}];"] if g.p(0.6) else [f"assign {a} = {{{n}{{clk}}}} & {e};"])
            if g.p(0.4) and any(f"logic [{n-1}:0] {a}" in d for d in decl): b = g.new("cv"); decl.append(f"logic [{n-1}:0] {b};"); relay(n, a, b); a = b
            ck["all"].append((a, n)); ck["G"] += low[1:] + [f"{a}[{i}]" for i in r.sample(range(n), 2)]
            if g.p(0.4): w = g.new("ck"); decl.append(f"logic {w};"); items.append([f"assign {w} = {a}[{choice(n.bit_length() - 1)}];"]); ck["G"].append(w)
        if "D" in doms:
            d = g.new("div"); decl.append(f"logic [2:0] {d} = 0;"); items.append([f"always_ff @({'posedge'} {r.choice(ck['P'])}) {d} <= {d} + 1;"])
            ck["D"] += [f"{d}[0]", f"{d}[1]"]
            if g.p(0.6): ck["D"].append(gate(f"{d}[0]", "D", ("latch", "falling")))
            if g.p(0.4): ck["D"].append(same(r.choice(ck["D"])))
            ck["data"].append(Sig(d, Vec(3), "P"))
        if latch_ok:   # clocks as data. They change at once with the edge, so registers on that edge don't read them.
            ck["data"] += [Sig(x, Vec(1), "PNpn", "clock") for x in r.sample(ck["P"] + ck["G"], min(3, len(ck["P"] + ck["G"])))]; m["latch"] = True
            if ck["all"] and "[" not in ck["all"][0][0] and any(f"logic [{ck['all'][0][1]-1}:0] {ck['all'][0][0]}" in x for x in decl): ck["data"].append(Sig(ck["all"][0][0], Vec(ck["all"][0][1]), "PNpn", "clock"))
        return ck

    def relay(g):
        if not any(x[0].startswith("module relay") for x in g.modules): g.modules.insert(0, ["module relay #(parameter int N = 1) (input logic [N-1:0] i, output logic [N-1:0] o);", "  assign o = i;", "endmodule"])

    def reset_of(g, m, decl, items):
        """The event and the condition of an asynchronous reset."""
        if not g.on("syncreset", 0.6): return "negedge rst_n", "!rst_n"
        if not m.get("rs"):   # it starts with rst_n and ends at a clock edge
            m["rs"] = True; decl += [f"logic rs = {int(not g.rst0)};", "wire arst;"]
            items += [["always_ff @(posedge clk or negedge rst_n) if (!rst_n) rs <= 0; else rs <= 1;"], ["assign arst = !(rst_n && rs);"]]
        return g.r.choice([("negedge rs", "!rs"), ("posedge arst", "arst"), ("posedge arst", "arst")])

    def process_kind(g):
        """How a process waits, and the time at which it writes."""
        r = g.r; k = r.choice(["edges", "late", "argument", "fork", "any", "none", "event", "while", "mailbox", "wait"])
        if k != "any": return k, {"edges": "P", "while": "P", "late": "T", "event": "T", "argument": "T"}.get(k, "N"), None
        return (k, "T", "disable fork;") if g.p(0.5) else (k, "N", "wait fork;")

    def process(g, s, sigs):
        """Code that waits for edges, delays or other code and writes the packed signal s. All reads are of settled values."""
        r = g.r; at = lambda e, n=2, more=(): g.value(s.t, n, Ctx([x for x in sigs if e not in x.src], locals_=list(more)))
        v, w = g.new("v"), g.new("v"); loc = [f"  static {s.t.decl()} {v} = {g.init(s.t)}, {w} = {g.init(s.t)};"]; both = [(v, s.t), (w, s.t)]
        k, last, tail = s.wait; last = last.lower() if last != "T" else last
        loop = r.choice(["forever", f"repeat ({r.randint(5, 40)})", "while (1)"]); clean = lambda x: [l for l in x if l]
        B = f"initial begin : {g.new('pr')}"
        if k == "edges": return [[B] + loc + [f"  {loop} begin", f"    @(posedge clk) {v} = {at('p')};", r.choice(["    @(negedge clk);", "    repeat (2) @(negedge clk);", "    @(posedge clk or negedge clk);"]),
                                f"    {w} = {g.value(s.t, 2, Ctx([x for x in sigs if not x.src & {'p', 'n'}], locals_=[(v, s.t)]))};", "    @(posedge clk);", f"    {s.name} <= {at('p', 2, both)};", "  end", "end"]]
        if k == "late": return [[r.choice(["always begin", "initial forever begin"]), "  @(posedge clk);", "  #4;", f"  {s.name} {r.choice(['=', '<='])} {at('T', 3)};", "end"]]
        if k == "argument":   # a task that waits after it was called and stores its argument then
            f = g.new("tw"); return [[f"task automatic {f}(input {s.t.decl()} a);", "  @(posedge clk);", "  #4;", f"  {s.name} = a;", "endtask"],
                                     [B] + loc + [f"  {loop} begin", "    @(negedge clk);", f"    {f}({at('n')});", "  end", "end"]]
        if k == "wait":
            q = [x for x in sigs if x.kind == "reg" and x.src == frozenset("P") and isinstance(x.t, Vec)]; hold = ""
            if q: x = r.choice(q); hold = f"wait ({x.name}{f'[{x.t.at(0)}]' if x.t.w > 1 and not x.t.word else ''} {r.choice(['==', '!='])} 0);"
            return [[B] + loc + clean(["  forever begin", "    @(posedge clk);", "    #4;", hold and "    " + hold, "    @(negedge clk);", f"    {s.name} <= {at('n', 3)};", "  end", "end"])]
        if k == "while": return [[B] + loc + ["  static int n = 0;", "  forever begin", "    n = 0;", f"    do begin @(posedge clk); n++; end while (n < {r.randint(2, 5)} && !({g.bit(1, Ctx([x for x in sigs if 'p' not in x.src]))}));", f"    {s.name} <= {at('p', 2, [('n', INT)])};", "  end", "end"]]
        if k in ("event", "mailbox"):
            # Verilator 5.050 misses some changes right after a get, so s gets the value at the next edge.
            e = g.new("ev"); head, send, get = (f"event {e};", f"-> {e};", f"@({e}) {v} = {at('T')};") if k == "event" else (f"mailbox #({s.t.decl()}) {e} = new;", f"{e}.put({v});", f"{e}.get({v});")
            return [[head], [B] + loc + ["  forever begin", "    @(posedge clk);", "    #4;", f"    {v} = {at('T')};", f"    {send}", "  end", "end"],
                    [f"initial begin : {g.new('pr')}"] + loc + ["  forever begin", f"    {get}", f"    {s.name} = {v};" if k == "event" else f"    @(negedge clk) {s.name} <= {v};", "  end", "end"]]
        a, b = f"begin #4; {v} = {at('T')}; end", f"begin @(negedge clk); {w} = {at('n')}; end"
        if g.p(0.5): a, b = b, a
        end = {"fork": ["join", ""], "any": ["join_any", tail], "none": ["join_none", "wait fork;"]}[k]
        # After join_any the first branch has finished 4 time units after the edge, and nothing else happens then.
        return [[B] + loc + clean([f"  {loop} begin", "    @(posedge clk);", "    fork", f"      {a}", f"      {b}", f"    {end[0]}", f"    {end[1]}" if end[1] else "",
                              f"    {s.name} <= {at(last, 2, both)};", "  end", "end"])]

    def reports(g, ck, sigs, decl, items):
        """Clocked blocks that only print, as checkers do. Most are silent for many cycles, then print at each edge for a while.
        Every line starts with RP and the time, because blocks that run at the same edge may print in any order."""
        r = g.r; n, h, o = g.new("rn"), g.new("rh"), g.new("ro"); at = r.choice([5, 9, 17]); q = g.vec()
        decl.append(f"int {n} = 0, {o} = 0; {q.decl()} {h} = {g.init(q)};")
        early = Ctx([x for x in sigs if "p" not in x.src])
        items.append([f"always_ff @(posedge clk) begin", f"  {n} <= {n} + 1;", f"  if ({n} % {at} == 3) {h} <= {g.value(q, 2, early)};", f"  if ({n} % {r.randint(2, 7)} == 0) {o} <= {o} + 1;", "end"])
        for _ in range(r.randint(2, 8)):
            dom = r.choice("PPPNG"); k = g.new("rp")
            names = ck["P" if dom != "G" else "G"] or ["clk"]; edge = f"{'negedge' if dom == 'N' else 'posedge'} {r.choice(names)}"
            own = [Sig(h, q, "P"), Sig(n, INT, "P")]
            c = Ctx([x for x in sigs if ("n" if dom == "N" else "p") not in x.src] + own * 2)
            low = r.randint(0, 45)
            when = r.choice([f"{n} % 64 == {r.randint(1, 55)}", f"{n} > {low} && {n} < {low + r.randint(2, 15)}", f"{h}[0]" if q.w > 1 else h, f"{h} == {h}_{k}", f"$time > {low * 10} && $time < {low * 10 + 95}", f"$time % 70 == {r.choice([5, 8, 3])}", ""])
            if "_rp" in when: decl.append(f"{q.decl()} {h}_{k} = {g.init(q)};"); items.append([f"always_ff @(posedge clk) if ({n} % 23 == 9) {h}_{k} <= {h};"])
            if when == "" or g.p(0.4): when = f"({when}) && {g.bit(2, c)}" if when else f"{g.bit(1, c)} && {g.bit(1, c)}"
            def text(more=()):
                """The format and the values of one line."""
                vs = [*more] + [r.choice([lambda: g.value(g.vec(), 1, c), lambda: o, lambda: n, lambda: h, lambda: g.value(g.vec(), 2, c)])() for _ in range(r.randint(0, 3))]
                vs = [v if v.isidentifier() else n if "{<<" in v or "{>>" in v else f"{{{v}}}" for v in vs]   # Verilator 5.050 prints too many bits of some signed values and casts
                return f'"RP %0t {k}{r.choice(["", ":", " %%"])}' + "".join(r.choice([" %0d", " %h", " %b", " %0h"]) if v not in more else " %0d" for v in vs) + '"' + "".join(f", {v}" for v in ["$time", *vs])
            def tell(more=()):
                x = r.random(); f = text(more)
                if x < 0.6: return [f"$display({f});"]
                if x < 0.75: return [f"$write({f[:f.index(chr(34), 1)]} \", {f[f.index(chr(34), 1) + 3:]});", f'$display("%0d", {o});']
                if x < 0.9: return [f"$fwrite({r.choice(['1', '32' + chr(39) + 'h8000_0001'])}, {f[:f.index(chr(34), 1)]}\\n\"{f[f.index(chr(34), 1) + 1:]});"]
                return [f"$display({f});", f"$display({text()});"]
            kind = r.choice(["if", "if", "if", "else", "assert", "count", "last", "case", "loop", "reset"]); pre = []; head = r.choice(["always_ff", "always", "always"])
            if kind == "if": body = [f"if ({when}) begin"] + ["  " + l for l in tell()] + ["end"]
            elif kind == "else": body = [f"if ({when}) begin"] + ["  " + l for l in tell()] + [f"end else if ({n} == {r.randint(1, 55)}) begin"] + ["  " + l for l in tell()] + ["end"]
            elif kind == "assert": body = [f"assert (!({when})) else begin"] + ["  " + l for l in tell()] + ["end"]
            elif kind == "count":   # counts its own runs or reports
                head = "always"; v = g.new("rv"); every = g.p(0.5); body = [f"static int {v} = 0;"] + ([f"{v} = {v} + 1;"] if every else []) + [f"if ({when}) begin"] + ([] if every else [f"  {v}++;"]) + ["  " + l for l in tell([v])] + ["end"]
            elif kind == "last":   # compares with the edge before
                v = g.new("rv"); head = "always"; e = g.value(q, 1, c); body = [f"static {q.decl()} {v} = {g.zero(q)};", f"automatic {q.decl()} {v}_ = {e};", f"if ({v} != {v}_ && ({when})) begin"] + ["  " + l for l in tell([v])] + ["end", f"{v} = {v}_;"]
            elif kind == "case": body = [f"case ({n}[{r.randint(3, 4)} +: 2])"] + [x for i in r.sample(range(4), 2) for x in [f"  {i}: if ({when}) begin"] + ["    " + l for l in tell()] + ["  end"]] + ["  default: ;", "endcase"]
            elif kind == "loop": v = g.new("i"); body = [f"for (int {v} = 0; {v} < {r.randint(2, 4)}; {v}++) if (({n} >> {v}) % 32 == {r.randint(1, 30)}) begin"] + ["  " + l for l in tell([v])] + ["end"]
            else: body = [f"if (!rst_n) begin if ({n} > 0) $display(\"RP %0t {k} reset\", $time); end else if ({when}) begin"] + ["  " + l for l in tell()] + ["end"]; edge += r.choice([" or negedge rst_n", ""])
            items.append([f"{head} @({edge}) begin"] + ["  " + l for l in body] + ["end"])
        if g.p(0.15): items.append([f"always @(posedge clk) if ({n} == {r.randint(20, 58)} && {g.bit(1, early)}) begin", f'  {r.choice(["$finish;", "$finish;", "$warning(;)".replace(";", chr(34) + "RP" + chr(34)) + ";"])}', "end"])

    def fields(g, m, sigs, decl, items):
        """A register whose fields have a clocked block each, with their own enables and resets. Some share a clock, some a block."""
        r = g.r; n = r.randint(3, 7); t = r.choice([Pk(n, g.width()), PkSt(n, r.choice(g.structs)) if g.structs else Pk(n, 90), r.choice(g.structs) if g.structs else Pk(n, 33), Ua(n, Vec(g.width()))])
        s = Sig(g.new("f"), t); decl.append(f"{s.decl()} = {g.init(t)};"); src = set(); ready = f"{g.bit(1, Ctx([x for x in sigs if not x.src & {'p', 'n'}]))}"
        ps = g.split(s.name, t); r.shuffle(ps)
        while ps:
            some = [ps.pop() for _ in range(min(len(ps), r.choice([1, 1, 1, 2])))]; d = r.choice("PPPPN"); src.add(d)
            c = Ctx([x for x in sigs if d.lower() not in x.src] + [Sig(s.name, t, d)])   # it may read the other fields
            body = [f"{q} <= {g.value(pt, 2, c)};" for q, pt in some]; reset = [f"{q} <= {g.init(pt)};" for q, pt in some]; k = r.random()
            if g.p(0.2):   # the block needs its process
                z = Sig(g.new("k"), INT, d); decl.append(f"int {z.name} = 0;"); sigs.append(z)
                body.append(r.choice([f"{z.name} <= {z.name} + (process::self() != null ? 1 : 2);", f"{z.name} <= {z.name} + $urandom_range(3, 3);"])); reset.append(f"{z.name} <= 0;")
            on = ready if g.p(0.6) else g.bit(1, c); edge = "posedge clk" if d == "P" else "negedge clk"
            if k < 0.5: how, active = g.reset_of(m, decl, items); edge += f" or {how}"
            else: active = "!rst_n"
            head = [f"if ({active}) begin"] + ["  " + l for l in reset] + [f"end else if ({on}) begin"] if k < 0.75 else [f"if ({on}) begin"]
            items.append([f"always_ff @({edge}) begin"] + ["  " + l for l in head + ["  " + l for l in body] + ["end"]] + ["end"])
        s.src = frozenset(src)
        return s if packed(t) else g.folded(s, decl, items)

    def choices(g, sigs, decl, items):
        """Elements that come from different places, put into one variable, and readers that choose one of them by an index."""
        r = g.r; n = r.choice([2, 3, 4, 5, 5, 8, 9, 9, 16, 17]); et = r.choice(g.structs) if g.structs and g.p(0.7) else g.vec(); new = []
        if isinstance(et, En) or getattr(et, "param", False) or getattr(et, "word", None): et = Vec(et.w if not getattr(et, "param", False) else 40)
        t = PkSt(n, et) if isinstance(et, St) else r.choice([Pk(n, et.w), Vec(n * et.w), Ua(n, Vec(et.w))]); flat = isinstance(t, Vec); each = []; srcs = set()
        for i in range(n):   # a register, or logic for the whole element or its fields
            e = Sig(g.new("e"), et); c = Ctx(sigs); k = r.random()
            if k < 0.4:
                c = Ctx([x for x in sigs if "p" not in x.src]); decl.append(f"{e.decl()} = {g.init(et)};"); e.src = frozenset("P")
                items.append([f"always_ff @(posedge clk) if ({g.bit(1, c)}) {e.name} <= {g.value(et, 2, c)};"])
            else:
                decl.append(f"{e.decl()};")
                for q, pt in (g.split(e.name, et) if k < 0.8 else [(e.name, et)]): items.append([f"assign {q} = {g.value(pt, r.choice([1, 1, 2]), c)};"])
                e.src = frozenset().union(*[x.src for x in c.read.values()])
            each.append(e); srcs |= e.src
        new += r.sample(each, min(n, 2))
        for _ in range(r.randint(1, 3)):   # the same elements, also in another order
            order = list(each)
            if g.p(0.4): order.reverse()
            b = Sig(g.new("b"), t, srcs); decl.append(f"{b.decl()};"); at = lambda i: f"{b.name}[({i}) * {et.w}{f' + {t.off}' if t.off else ''} +: {et.w}]" if flat else f"{b.name}[{t.at(i)}]"
            if isinstance(t, Ua) or flat and t.asc or g.p(0.4): items += [[f"assign {at(i)} = {e.name};"] for i, e in enumerate(order)]
            else: items.append([f"assign {b.name} = {{{', '.join(e.name for e in (order if t.asc else order[::-1]))}}};"])
            if packed(t): new.append(b)
            for _ in range(r.randint(1, 3)):
                clocked = g.p(0.3); c = Ctx([x for x in sigs if not clocked or "p" not in x.src]); way = r.random(); i = g.index(n, c)
                if clocked and "p" in srcs: continue
                ft, f = et, ""
                if isinstance(et, St) and way < 0.6: q, ft = r.choice(et.fields); f = "." + q
                y = Sig(g.new("y"), ft); v = at(i) + f; bits = f"{ft.w}'({v})" if g.p(0.2) and isinstance(ft, Vec) and not isinstance(ft, En) else v
                if clocked: decl.append(f"{y.decl()} = {g.init(ft)};"); items.append([f"always_ff @(posedge clk) if ({g.bit(1, c)}) {y.name} <= {bits};"]); y.src = frozenset("P")
                elif g.p(0.3) and isinstance(ft, Vec) and not isinstance(ft, En):   # no element for some numbers
                    j = g.new("i"); decl.append(f"{y.decl()};"); items.append(["always_comb begin", f"  automatic int {j} = {i};", f"  {y.name} = {j} == {r.randrange(n)} ? {g.init(ft)} : {at(j)}{f};", "end"])
                else: decl.append(f"{y.decl()};"); items.append([f"assign {y.name} = {bits};"])
                if not clocked: y.src = frozenset(srcs).union(*[x.src for x in c.read.values()])
                new.append(y)
        return new

    def forces(g, sigs, decl, items):
        """Logic, nets and registers that clocked and waiting processes force to a constant or to another signal, and release."""
        r = g.r; new = []; k = g.new("fc"); decl.append(f"int {k} = 0;"); items.append([f"always_ff @(posedge clk) {k} <= {k} + 1;"])
        for _ in range(r.randint(1, 4)):
            dom = r.choice("PPNT"); t = g.vec() if g.p(0.7) else r.choice(g.structs or [Vec(40)]); kind = r.choice(["wire", "logic", "reg", "clock"])
            if isinstance(t, En) or getattr(t, "param", False): t = Vec(t.w if not getattr(t, "param", False) else 8)
            s = Sig(g.new("fo"), t); e = {"P": "p", "N": "n"}.get(dom, "T"); c = Ctx([x for x in sigs if not x.src & {"p", "n", "T"}])
            if kind == "clock":   # the clock of a register is held
                dom = "N"; ck, kn = g.new("ck"), g.new("fc"); target, tt = ck, Vec(1); c = Ctx([x for x in sigs if x.src <= frozenset("N")] + [Sig(kn, INT, "N")])
                decl += [f"int {kn} = 0;", f"wire {ck};", f"{s.decl()} = {g.init(t)};"]; items.append([f"always_ff @(negedge clk) {kn} <= {k};"])
                items += [[f"assign {ck} = clk & {kn}[{r.randint(0, 2)}];"], [f"always_ff @(posedge {ck}) {s.name} <= {g.value(t, 2, c)};"]]; s.src = frozenset("P")
            else:
                target, tt = s.name, t
                if kind == "reg": decl.append(f"{s.decl()} = {g.init(t)};"); items.append([f"always_ff @(posedge clk) if ({g.bit(1, c)}) {s.name} <= {g.value(t, 2, c)};"]); src = {"P"}
                else:
                    decl.append((f"wire {t.decl()} " if kind == "wire" and not getattr(t, "word", None) else f"{t.decl()} ") + f"{s.name};"); items.append([f"assign {s.name} = {g.value(t, 2, c)};"]); src = set().union(*[x.src for x in c.read.values()])
                s.src = frozenset(src | {dom, e})
            follow = [x for x in sigs if x.kind == "reg" and x.t is t and x.src <= frozenset("PN")] if kind != "clock" and g.known_faults else []
            at = sorted(r.sample(range(3, 56), r.choice([1, 2, 2, 4]))); acts = []
            for j, when in enumerate(at):
                if j % 2 == 0:
                    acts.append((when, f"force {target} = {r.choice(follow).name if follow else '0' if kind == 'clock' else g.init(tt)};"))
                    if follow: s.src |= {"P", "N"}
                elif g.p(0.85): acts.append((when, f"release {target};"))
            if dom == "T": items.append(["initial begin"] + [f"  wait ({k} == {w}); #4 {a}" for w, a in acts] + ["end"])
            else: items.append([f"always @({'posedge' if dom == 'P' else 'negedge'} clk) begin"] + [f"  {'else ' if j else ''}if ({k} == {w}) {a}" for j, (w, a) in enumerate(acts)] + ["end"])
            new.append(s)
        return new

    def calls(g, sigs, decl, items):
        """A clocked block that writes variables of the module through C functions and in the actions of assertions, and schedules
        stores to wide memories. Other logic reads all of them. Returns the variables."""
        r = g.r; dom = r.choice("PPN"); e = dom.lower(); c = Ctx([x for x in sigs if e not in x.src]); new = []; out = []
        now, later = frozenset(dom + e), frozenset(dom)
        def var(t, src):
            s = Sig(g.new("k"), t, src); decl.append(f"{s.decl()} = {g.init(t)};"); new.append(s); return s
        def place(t):
            """A variable of type t that changes at once, or an element of one."""
            if g.p(0.6): return var(t, now).name
            n = r.randint(2, 9); s = var(Ua(n, t), now); return f"{s.name}[{g.index(n, c)}]"
        for _ in range(r.randint(1, 4)):
            k = r.choice(["next", "not", "long", "mix", "turn", "swap", "reverse", "assert", "assert", "memory", "memory", "copy"]); own = c.with_(sigs=c.sigs + new)
            if k == "next": l = [f"c_next({g.value(BITS(100), 2, own)}, {place(BITS(100))});"]
            elif k == "not": l = [f"c_not({g.value(BITS(40, 'logic'), 2, own)}, {place(BITS(40, 'logic'))});"]
            elif k == "long": l = [f"{place(LONG)} = c_long({g.value(LONG, 2, own)}, {g.value(INT, 1, own)});"]
            elif k == "mix": s = var(INT, later); l = [f"{s.name} <= c_mix({g.value(INT, 2, own)}, {s.name});"]
            elif k == "turn": l = [f"c_turn({place(INT)}, {g.value(INT, 2, own)});"]
            elif k == "swap": a, b = place(BITS(128)), place(BITS(128)); s = var(INT, later); l = [f"{s.name} <= c_swap({a}, {b});"]
            elif k == "reverse":
                n = r.randint(2, 6); a, b = var(Ua(n, INT), now).name, var(Ua(n, INT), now).name
                l = [f"{a}[{g.index(n, c)}] = {g.value(INT, 2, own)};", f"c_reverse({a}, {b});"]
            elif k == "assert":
                t = g.vec(); op = r.choice(["=", "<="]); s = var(t, now if op == "=" else later); store = lambda: f"{s.name} {op} {g.value(t, 2, own)}"
                l = [f"assert ({g.bit(2, own)}) {r.choice(['', store() + '; '])}else {store()};"]
            elif k == "memory":   # some words of an entry, and the old entry
                n, w = r.choice([4, 8, 32]), r.choice([3, 4, 5]); s, q = var(Ua(n, Vec(32 * w)), later), var(Vec(32 * w), later); i = g.new("i")
                l = [f"for (int {i} = 0; {i} < {w}; {i}++) if ({g.bit(1, own.with_(loops=[(i, w)]))}) {s.name}[{g.index(n, own)}][{i}*32 +: 32] <= {g.value(Vec(32), 2, own)};" if g.p(0.6) else f"{s.name}[{g.index(n, own)}] <= {g.value(Vec(32 * w), 2, own)};",
                     f"{q.name} <= {s.name}[{g.index(n, own)}];"]
            else:   # an entry that changes at once
                n, w = r.choice([4, 8, 32]), r.choice([66, 96, 128, 160]); s = var(Ua(n, Vec(w)), now); a, b = g.index(n, own), g.index(n, own)
                l = [f"{s.name}[{a}] = {s.name}[{b}] ^ {g.value(Vec(w), 2, own)};"]
            if g.p(0.6): l = [f"if ({g.bit(2, own)}) begin"] + ["  " + x for x in l] + ["end"]
            out += l
        for x in [x for x in new if isinstance(x.t, Ua)]:   # Verilator 5.050 forgets an array between edges if only this block uses it
            i = c.with_(); i.read = {}; at = g.index(x.t.n, i); y = Sig(g.new("k"), x.t.e, x.src.union(*[z.src for z in i.read.values()])); decl.append(f"{y.decl()};"); items.append([f"assign {y.name} = {x.name}[{at}];"]); new.append(y)
        edge = f"{'posedge' if dom == 'P' else 'negedge'} clk"
        if g.p(0.35):   # the block needs its process
            s = var(INT, later); out.append(r.choice([f"if (process::self() != null) {s.name} <= {s.name} + 1;", f"{s.name} <= {s.name} + $urandom_range(3, 3);", f"begin process me; me = process::self(); if (me.status() == process::RUNNING) {s.name} <= {s.name} + 5; end"]))
        if g.p(0.25): items.append(["initial begin", "  forever begin", f"    @({edge});"] + ["    " + l for l in out] + ["  end", "end"])
        else: items.append([f"always @({edge}) begin"] + ["  " + l for l in out] + ["end"])
        return new

    def assertion(g, s, sigs, top):
        """An assertion that counts in s how often it fails, or a cover statement that counts matches."""
        r = g.r; c = Ctx([x for x in sigs if "p" not in x.src and x is not s]); X = lambda d=2: g.bit(d, c); n = g.new("as")
        count = f"{s.name}_c {{}} {s.name}_c + 1;"; q = r.random()
        if q < 0.3: return [["always_ff @(posedge clk) begin", f"  {n}: assert ({X()}) {'' if g.p(0.6) else count.format('<=').replace('+ 1;', '+ 2;')}else {count.format('<=')}", "end"]]
        def V():
            x = g.expr(1, c)[0]; k = r.random()
            if k < 0.35: return f"({x} == $past({x}{r.choice(['', '', ', 2'])}))"
            if k < 0.7: return f"{r.choice(['$rose', '$fell', '$stable', '$changed'])}({X(1) if g.p(0.5) else x})"
            return X()
        ready = f"{s.name}_n > 4"
        body = r.choice([f"{ready} |-> {V()}", f"{ready} && {V()} |-> {V()}", f"{ready} && {V()} |=> {V()}", f"{ready} && {V()} |-> ##{r.randint(1, 3)} {V()}", f"{ready} && {V()} ##1 {V()} |-> {V()}", f"not ({ready} && {V()})"])
        if "|=>" not in body and "##" not in body and top and g.p(0.5): body = f"disable iff (!rst_n) {body}"
        out = [[f"always_ff @(posedge clk) if ({s.name}_n < 9) {s.name}_n <= {s.name}_n + 1;"]]
        if g.known_faults and g.p(0.2): return out + [[f"{n}: cover property (@(posedge clk) {ready} && {V()}) {count.format('=')}"]]
        if g.p(0.3): return out + [[f"property {n}_p;", f"  @(posedge clk) {body};", "endproperty"], [f"{n}: assert property ({n}_p) else {count.format('=')}"]]
        return out + [[f"{n}: assert property (@(posedge clk) {body}) else {count.format('=')}"]]

    def design(g):
        r = g.r; g.noreset = set(); g.sampled = g.p(0.35) or g.four
        g.make_enums(); g.make_structs(); g.use2 = g.on("clk2", 0.6); g.edge2 = r.choice(["posedge clk2", "negedge clk2"])
        if not g.use2 and g.on("delay", 0.3): g.delay = "#1 "
        g.rst0 = g.on("rst0", 0.6); pack = g.typedefs()
        if g.on("pack"):
            body = []; g.modparams = []; g.maskparams = []; g.W = 8
            for i in range(r.randint(0, 3)):
                w = g.width(); sg = g.on("signed", 0.4); g.pkgparams.append((f"K{i}", w, sg)); body.append(f"localparam logic {'signed ' if sg else ''}[{w-1}:0] K{i} = {g.const(w, sg)};")
            for i in range(r.randint(0, 2)):
                g.modparams = list(g.pkgparams); f, t = g.function([]); body += t; g.pkgfuncs.append(f)
            if g.on("task"): f, t = g.task(); body += t; g.pkgfuncs.append(f)
            pack = ["package pk;"] + ["  " + l for l in pack + body] + ["endpackage", "import pk::*;"]
            if g.p(0.4):
                for i, f in enumerate(g.pkgfuncs): g.pkgfuncs[i] = dict(f, name="pk::" + f["name"])
                g.pkgparams = [("pk::" + n, w, sg) for n, w, sg in g.pkgparams]
        if g.style["import"] > 0.5:
            show = lambda t, out=False: f"{'output' if out else 'input'} {t.word}"
            pack += [f'import "DPI-C" {r.choice(["pure ", ""]) if ret else ""}function {ret.word if ret else "void"} {n}(' + ", ".join([f"{show(t)} a{i}" for i, t in enumerate(args)] + ([f"{show(out, True)} z"] if out else [])) + ");" for n, args, ret, out in C_FUNCTIONS]
            pack += ['import "DPI-C" function int c_text(input string a);', 'import "DPI-C" function void c_reverse(input int a[], output int z[]);',
                     'import "DPI-C" function void c_turn(inout int a, input int b);', 'import "DPI-C" function int c_swap(inout bit [127:0] a, inout bit [127:0] b);']
            g.pkgfuncs = g.pkgfuncs + [{"name": n, "args": args, "ret": ret, "reads": [], "out": out} for n, args, ret, out in r.sample(C_FUNCTIONS, 3)]
        ms = []
        for i in range(r.choice([0, 0, 1, 1, 2, 3]) if g.size >= 1 else r.choice([0, 0, 0, 1])): ms.append(g.module(f"m{i}", ms[-2:]))
        dut = g.module("dut", ms[-3:], True)
        L = ["// verilator lint_off DUMMY" if False else f"// random design, seed {g.seed}"]; casts = len(L); L += pack
        for m in g.modules: L += m
        cyc = 60
        T = ["module t(input logic clk);" if g.four else "module t;", "  logic rst_n = 1, clk2 = 0;" if g.four else f"  logic clk = 0, rst_n = {int(not g.rst0)}, clk2 = 0;", "  int cyc = 0;", f"  localparam int W = {dut['W']};", f"  logic [63:0] s0 = 64'h{r.getrandbits(64)|1:x}, s1 = 64'h{r.getrandbits(64)|2:x};"]
        T += ["  function automatic logic [63:0] nx(input logic [63:0] v);", "    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;", "  endfunction"]
        T += [f"  {s.decl()} = {g.init(s.t)};" for s in dut["ins"]] + [f"  {s.decl()};" for s in dut["outs"]]
        con = ", ".join(f".{s.name}({s.name})" for s in dut["ins"] + dut["outs"])
        T += [f"  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), {con});"]
        if not g.four: T += ["  " + l for i in g.tied_writes(r.choice(["dut.", "t.dut.", "$root.t.dut."]), dut) for l in i]
        T += ["  always @(posedge clk) begin", "    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;"]
        def drive(n, t, k):
            if isinstance(t, Ua): return [x for i in range(t.n) for x in drive(f"{n}[{t.at(i)}]", t.e, k + i * 5)]
            if isinstance(t, Us): return [x for i, (f, y) in enumerate(t.fields) for x in drive(f"{n}.{f}", y, k + i * 7)]
            e = " , ".join(f"s{j%2} >> {(k + 11*j) % 23}" for j in range((t.w + 63) // 64))
            e = "{" + e + "}" if t.w > 64 else e
            en = r.choice(["", "", f"if (s1[{k % 60} +: 2] == 0) "])
            return [f"    {en}{n} <= {t.word + chr(39) + '(' if isinstance(t, En) else ''}{t.w}'({e}){')' if isinstance(t, En) else ''};"]
        for i, s in enumerate(dut["ins"]):
            if not g.on("tied", 0.3): T += drive(s.name, s.t, i * 9 + 1)
        clk2 = [f"  initial begin #1; forever #{r.choice([5, 15, 20, 35])} clk2 = ~clk2; end"] if g.use2 else []
        outs = []
        def flat(n, t):
            if isinstance(t, Ua):
                for i in range(t.n): flat(f"{n}[{t.at(i)}]", t.e)
            elif isinstance(t, Us):
                for f, y in t.fields: flat(f"{n}.{f}", y)
            else: outs.append(n)
        for s in dut["outs"]: flat(s.name, s.t)
        show = '$display("%0d ' + " ".join("%h" for _ in outs) + '", cyc, ' + ", ".join("{" + o + "}" for o in outs) + ");"
        if g.four:
            T += ["    rst_n <= !(cyc inside {2, 3, 30});", f"    {show}", f"    if (cyc == {cyc}) $finish;", "  end"]
        elif g.sampled:   # reads at the clock edge, as most real designs do
            T += [f"    {show}", f"    if (cyc == {cyc}) $finish;", "  end", "  always #5 clk = ~clk;"] + clk2
            T += [f"  initial begin {'' if g.rst0 else '#' + str(r.choice([2, 12, 17])) + ' rst_n = 0; '}#{r.choice([10, 30]) + 2 * g.rst0} rst_n = 1; #200 rst_n = 0; #20 rst_n = 1; end"]
        else:
            T += ["  end"]
            if g.p(0.5): T += clk2 + ["  always #5 clk = ~clk;", f"  initial begin #8; repeat ({cyc}) begin {show} #5 {show} #5; end $finish; end",
                               f"  initial begin #7 {'' if g.rst0 else 'rst_n = 0; '}#20 rst_n = 1; #200 rst_n = 0; #20 rst_n = 1; end"]
            else: T += ([f"  initial begin #2; forever #{r.choice([13, 26])} clk2 = ~clk2; end"] if g.use2 else []) + ["  initial begin", f"    for (int k = 0; k < {cyc}; k++) begin", "      #5 clk = 1; #2 rst_n = (k % 23) != 3;", f"      #1 {show} #2 clk = 0;", f"      #3 {show}", "    end", "    $finish;", "  end"]
        casts += "package pk;" in pack   # a package sees nothing outside
        L[casts:casts] = [f"typedef logic [{w-1}:0] b{w}_t;" for w in sorted(g.casts)]
        return "\n".join(L + T + ["endmodule"]) + "\n"


if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("seed", type=int); a.add_argument("--size", type=float, default=1.0); a.add_argument("--four", action="store_true", help="only what four-state models accept"); a.add_argument("--known-faults", action="store_true", help="also code that Verilator 5.050 is known to get wrong"); a.add_argument("--plain", action="store_true", help="only what Icarus 12 reads"); a = a.parse_args()
    sys.setrecursionlimit(10000)
    sys.stdout.write(Gen(a.seed, a.size, a.four, a.known_faults, a.plain).design())
