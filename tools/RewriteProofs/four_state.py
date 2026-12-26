"""The same expressions as in expressions.py with four-state values: 0, 1, x and z, from the tables of IEEE 1800-2023.

A value has two planes, as in the models: a bit is 0 with (a, b) = (0, 0), 1 with (1, 0), z with (0, 1) and x with (1, 1).
"""
import z3
import expressions as two
from expressions import E, EDGES, bit


class Four:
    def __init__(self, a, b): self.a, self.b = a, b
    def size(self): return self.a.size()
    def unknown(self): return self.b != 0
    def known(self): return self.b == 0
    def zeros(self): return ~self.a & ~self.b
    def ones(self): return self.a & ~self.b


def every(f, *values): return Four(f(*[v.a for v in values]), f(*[v.b for v in values]))
def If(c, x, y): return every(lambda p, q: z3.If(c, p, q), x, y)
def Extract(high, low, x): return every(lambda p: z3.Extract(high, low, p), x)
def Concat(*xs): return every(lambda *p: z3.Concat(*p), *xs) if len(xs) > 1 else xs[0]
def simplify(x): return every(z3.simplify, x)
def number(value, w): return Four(z3.BitVecVal(value, w), z3.BitVecVal(0, w))
def all_x(w): return Four(z3.BitVecVal(-1, w), z3.BitVecVal(-1, w))
def variable(name, w): return Four(z3.BitVec(name, w), z3.BitVec(name + ".b", w))
def extend(x, w, signed): return every(lambda p: two.extend(p, w, signed), x)
def truth(x): return x.ones() != 0          # as in `if`: x and z don't count (12.4)
def false(x): return x.b | x.a == 0
def one_bit(yes, no): return If(yes, number(1, 1), If(no, number(0, 1), all_x(1)))
def is_case(x, y): return z3.And(x.a == y.a, x.b == y.b)
def two_state(x): return Four(x.ones(), z3.BitVecVal(0, x.size()))
def flat(x, w=None):
    """One plain value to compare: both planes, each filled up to w bits."""
    w = w or x.size()
    return z3.Concat(two.extend(x.b, w, False), two.extend(x.a, w, False))


def fixed(text, w, signed, value, parts=(), leaf=False):
    return E(text, w, signed, lambda W, S: extend(value(), W, S and signed), parts, leaf)


class Variable(two.Variable):
    two_state = False
    def __init__(self, name, w, signed=False, left=None, right=0, term=None):
        super().__init__(name, w, signed, left, right, term or variable(name, w))
    def read(self): return fixed(self.name, self.w, self.signed, lambda: self.term, leaf=True)


def constant(r, w=None):
    e = two.constant(r, w)
    if r.random() < .6: return fixed(e.text, e.w, e.signed, lambda: Four(e.term(), z3.BitVecVal(0, e.w)), leaf=True)
    w = min(e.w, 80)
    a, b = r.getrandbits(w), r.getrandbits(w) & r.getrandbits(w)
    if r.random() < .3: a, b = r.choice([(0, (1 << w) - 1), ((1 << w) - 1, (1 << w) - 1)])
    digits = "".join("01zx"[(a >> i & 1) + 2 * (b >> i & 1)] for i in reversed(range(w)))
    return fixed(f"{w}'{'s' if e.signed else ''}b{digits}", w, e.signed, lambda: Four(z3.BitVecVal(a, w), z3.BitVecVal(b, w)), leaf=True)


def sized_number(w, value): return fixed(f"{w}'d{value}", w, False, lambda: number(value, w), leaf=True)
def fill(ones, r=None):
    kind = r.choice("01xz") if r else "1" if ones else "0"
    return E("'" + kind, 1, False, lambda W, S: Four(z3.BitVecVal(-1 if kind in "1x" else 0, W), z3.BitVecVal(-1 if kind in "xz" else 0, W)), leaf=True)


# ---- operators
def binary(op, a, b):
    def term(W, S):
        x, y = a.term(W, S), b.term(W, S)
        if op in ("&", "|"):   # tables 11-11 and 11-12: a 0 decides &, a 1 decides |
            zero = x.zeros() | y.zeros() if op == "&" else x.zeros() & y.zeros()
            one = x.ones() & y.ones() if op == "&" else x.ones() | y.ones()
            return Four(~zero, ~(zero | one))
        if op in ("^", "~^", "^~"):
            b_ = x.b | y.b
            return Four((x.a ^ y.a if op == "^" else ~(x.a ^ y.a)) | b_, b_)
        bad = z3.Or(x.unknown(), y.unknown())   # 11.4.3
        if op in "/%": bad = z3.Or(bad, y.a == 0)
        value = {"+": lambda: x.a + y.a, "-": lambda: x.a - y.a, "*": lambda: x.a * y.a, "/": lambda: x.a / y.a if S else z3.UDiv(x.a, y.a),
                 "%": lambda: z3.SRem(x.a, y.a) if S else z3.URem(x.a, y.a)}[op]()
        return If(bad, all_x(W), Four(value, z3.BitVecVal(0, W)))
    return E(f"({a.text} {op} {b.text})", max(a.w, b.w), a.signed and b.signed, term, (a, b))


def unary(op, a):
    def term(W, S):
        x = a.term(W, S)
        if op == "+": return x   # VeloSim and Icarus keep x and z bits as they are
        if op == "~": return Four(~x.a | x.b, x.b)
        return If(x.unknown(), all_x(W), Four(-x.a, z3.BitVecVal(0, W)))
    return E(f"({op}{a.text})", a.w, a.signed, term, (a,))


def shift(op, a, b):
    def term(W, S):
        x, by = a.term(W, S), b.term()
        amount = two.fixed("", by.size(), False, lambda: by.a)
        plane = lambda p: two.shift(op, two.E("", W, S, lambda w, s: p), amount).term(W, S)
        return If(by.unknown(), all_x(W), every(plane, x))   # 11.4.10. The sign bit fills in, also if it is x
    return E(f"({a.text} {op} {b.text})", a.w, a.signed, term, (a, b))


def equal(x, y, care=None):
    """==: a known difference decides, otherwise an unknown bit makes the result x (11.4.5). `care` leaves out bits."""
    care = z3.BitVecVal(-1, x.size()) if care is None else care
    differ = (x.a ^ y.a) & ~x.b & ~y.b & care != 0
    unknown = (x.b | y.b) & care != 0
    return one_bit(z3.And(z3.Not(differ), z3.Not(unknown)), differ)


def invert(x): return Four(~x.a | x.b, x.b)


def compare(op, a, b):
    w, signed = max(a.w, b.w), a.signed and b.signed
    def value():
        x, y = a.term(w, signed), b.term(w, signed)
        if op == "==": return equal(x, y)
        if op == "!=": return invert(equal(x, y))
        if op == "==?": return equal(x, y, ~y.b)   # x and z of the right side match anything (11.4.6)
        if op == "!=?": return invert(equal(x, y, ~y.b))
        if op in ("===", "!=="): return Four(bit(is_case(x, y) == (op == "===")), z3.BitVecVal(0, 1))
        less = {"<": lambda: x.a < y.a if signed else z3.ULT(x.a, y.a), "<=": lambda: x.a <= y.a if signed else z3.ULE(x.a, y.a),
                ">": lambda: x.a > y.a if signed else z3.UGT(x.a, y.a), ">=": lambda: x.a >= y.a if signed else z3.UGE(x.a, y.a)}[op]()
        known = z3.And(x.known(), y.known())
        return one_bit(z3.And(known, less), z3.And(known, z3.Not(less)))
    return fixed(f"({a.text} {op} {b.text})", 1, False, value, (a, b))


def logical(op, a, b=None):
    def value():
        x = a.term()
        if op == "!": return one_bit(false(x), truth(x))
        y = b.term()
        if op == "&&": return one_bit(z3.And(truth(x), truth(y)), z3.Or(false(x), false(y)))
        if op == "||": return one_bit(z3.Or(truth(x), truth(y)), z3.And(false(x), false(y)))
        if op == "->": return one_bit(z3.Or(false(x), truth(y)), z3.And(truth(x), false(y)))
        return one_bit(z3.Or(z3.And(truth(x), truth(y)), z3.And(false(x), false(y))), z3.Or(z3.And(truth(x), false(y)), z3.And(false(x), truth(y))))
    return fixed(f"(!{a.text})" if op == "!" else f"({a.text} {op} {b.text})", 1, False, value, (a,) if b is None else (a, b))


def reduction(op, a):
    def value():
        x = a.term()
        if op in ("&", "~&"): out = one_bit(x.ones() == -1, x.zeros() != 0)
        elif op in ("|", "~|"): out = one_bit(x.ones() != 0, x.zeros() == -1)
        else:
            odd = two.reduction("^", two.fixed("", a.w, False, lambda: x.a)).term() == 1
            out = one_bit(z3.And(x.known(), odd), z3.And(x.known(), z3.Not(odd)))
        return invert(out) if op.startswith("~") else out
    return fixed(f"({op}{a.text})", 1, False, value, (a,))


def choice(c, a, b):
    def term(W, S):
        on, x, y = c.term(), a.term(W, S), b.term(W, S)
        same = ~(x.a ^ y.a) & ~(x.b ^ y.b)   # table 11-20. Two z bits stay z in VeloSim and Icarus
        return If(truth(on), x, If(false(on), y, Four(x.a & same | ~same, x.b & same | ~same)))
    return E(f"({c.text} ? {a.text} : {b.text})", max(a.w, b.w), a.signed and b.signed, term, (c, a, b))


def concat(*parts):
    return fixed("{" + ", ".join(p.text for p in parts) + "}", sum(p.w for p in parts), False, lambda: Concat(*[p.term() for p in parts]), parts)


def repeat(n, a): return fixed(f"{{{n}{{{a.text}}}}}", n * a.w, False, lambda: Concat(*[a.term()] * n), (a,))
def stored(a, w): return extend(a.term(max(w, a.w), a.signed), w, False)
def size_cast(w, a): return fixed(f"{w}'({a.text})", w, a.signed, lambda: stored(a, w), (a,))
def sign_cast(signed, a, system):
    name = ("$signed" if signed else "$unsigned") if system else ("signed'" if signed else "unsigned'")
    return fixed(f"{name}({a.text})", a.w, signed, lambda: a.term(), (a,))
def type_cast(name, w, signed, a):
    kept = name in ("logic", "integer")   # the others have two states: x and z become 0 (6.3.1)
    return fixed(f"{name}'({a.text})", w, signed, lambda: stored(a, w) if kept else two_state(stored(a, w)), (a,))


def inside(a, items):
    """The comparisons are those of ==? (11.4.13), joined by |."""
    def value():
        yes, no = [], []
        for item in items:
            if isinstance(item, tuple): found = logical("&&", compare(">=", a, item[0]), compare("<=", a, item[1])).term()
            else: found = compare("==?", a, item).term()
            yes.append(truth(found))
            no.append(false(found))
        return one_bit(z3.Or(yes), z3.And(no))
    e = two.inside(a, items)
    return fixed(e.text, 1, False, value, e.parts)


def counted(name, a):
    e = two.counted(name, a)
    def value():
        x = a.term()
        counts = two.counted(name, two.fixed("", a.w, False, x.ones)).term()   # only bits that are 1 count (20.9)
        out = Four(counts, z3.BitVecVal(0, e.w))
        return If(x.unknown(), all_x(32), out) if name == "$clog2" else out
    return fixed(e.text, e.w, e.signed, value, (a,))


def is_unknown(a): return fixed(f"$isunknown({a.text})", 1, False, lambda: Four(bit(a.term().unknown()), z3.BitVecVal(0, 1)), (a,))


def power(a, n):
    def term(W, S):
        x = a.term(W, S)
        plain = two.power(two.E("", W, S, lambda w, s: x.a), n).term(W, S)
        return If(x.unknown(), all_x(W), Four(plain, z3.BitVecVal(0, W)))
    return E(f"({a.text} ** {n})", a.w, a.signed, term, (a,))


def power_of_two(w, b):
    def term(W, S):
        x = b.term()
        plain = two.power_of_two(w, two.fixed("", b.w, b.signed, lambda: x.a)).term(W, S)
        return If(x.unknown(), all_x(W), Four(plain, z3.BitVecVal(0, W)))
    return E(f"({w}'d2 ** {b.text})", w, False, term, (b,))


# ---- selects. A place is (its value, whether it is known).
def moved(value, lo, n, outside):
    """n bits from bit `lo` on. Bits outside are x (11.5.1)."""
    w = value.size()
    size = max(lo.size(), (w + 2 * n).bit_length() + 2, w + 2 * n) + 1
    by = z3.SignExt(size - lo.size(), lo)
    padded = extend(Concat(outside, value, outside), size, False)
    return If(z3.And(by > -n, by < w), every(lambda p: z3.Extract(n - 1, 0, z3.LShR(p, by + n)), padded), all_x(n))


def position(index, in_function=False):
    """The value of an index with a sign, by the same rule as two.position()."""
    x = index.term()
    return two.extend(x.a, max(index.w, 34) + 4, index.signed or not in_function and index.w in (32, 64)), x.known()


def place(v, index, n, kind):
    i, known = position(index, getattr(v, "in_function", False))
    low = i if kind != "-:" else i - (n - 1)
    return (low - v.right if v.down() else v.right - (low + (n - 1))), known


def at_place(value, at, n): return If(at[1], moved(value, at[0], n, all_x(n)), all_x(n))


def store(old, at, bits):
    """`old` with the bits stored at a place. Bits outside are lost, and all if the place is unknown (11.5.1)."""
    w, n, lo = old.size(), bits.size(), at[0]
    size = max(lo.size(), w + 2 * n) + 1
    by = z3.SignExt(size - lo.size(), lo)
    put = lambda p: z3.Extract(n + w - 1, n, z3.ZeroExt(size - n, p) << by + n)
    mask = put(z3.BitVecVal(-1, n))
    return If(z3.And(at[1], by > -n, by < w), Four(old.a & ~mask | put(bits.a), old.b & ~mask | put(bits.b)), old)


def select(v, index, n=1, kind="bit"):
    text = f"{v.name}[{index.text}]" if kind == "bit" else f"{v.name}[{index.text} {kind} {n}]"
    kept = two_state if v.two_state else lambda x: x   # such a type reads 0 outside
    return fixed(text, n, False, lambda: kept(at_place(v.term, place(v, index, n, kind), n)), (index,))


def part(v, lo, n):
    e = two.part(v, lo, n)
    return fixed(e.text, n, False, lambda: Extract(lo + n - 1, lo, v.term), leaf=True)


def concat_part(c, lo, n): return fixed(f"{c.text}[{lo + n - 1}:{lo}]", n, False, lambda: Extract(lo + n - 1, lo, c.term()), (c,))


class Packed(two.Packed):
    def __init__(self, name, count, w, signed, up=False):
        super().__init__(name, count, w, signed, up)
        self.term = variable(name, count * w)
    def read(self): return fixed(self.name, self.count * self.w, self.signed, lambda: self.term, leaf=True)
    def element(self, index, inner=None):
        i, known = position(index)
        k = self.count - 1 - i if self.up else i
        def value():
            inside = z3.And(known, k >= 0, k < self.count)
            whole = If(inside, moved(self.term, z3.SignExt(12, k) * self.w, self.w, all_x(self.w)), all_x(self.w))
            return whole if inner is None else Extract(inner[1], inner[0], whole)
        text = f"{self.name}[{index.text}]" + ("" if inner is None else f"[{inner[1]}:{inner[0]}]")
        return fixed(text, self.w if inner is None else inner[1] - inner[0] + 1, False, value, (index,))


class Record(two.Record):
    def __init__(self, name, fields, signed):
        super().__init__(name, fields, signed)
        self.term = variable(name, self.w)
    def read(self): return fixed(self.name, self.w, self.signed, lambda: self.term, leaf=True)
    def field(self, k):
        low = sum(w for _, w, _ in self.fields[k + 1:])
        name, w, signed = self.fields[k]
        return fixed(f"{self.name}.{name}", w, signed, lambda: Extract(low + w - 1, low, self.term), leaf=True)


class Memory(two.Memory):
    def __init__(self, name, count, w, signed, first=0):
        super().__init__(name, count, w, signed, first)
        self.terms = [variable(f"{name}.{i}", w) for i in range(count)]
    def element(self, index):
        def value():
            i, known = position(index)
            out = all_x(self.w)
            for k, x in enumerate(self.terms): out = If(z3.And(known, i == k + self.first), x, out)
            return out
        return fixed(f"{self.name}[{index.text}]", self.w, self.signed, value, (index,))


class Writer(two.Writer):
    def fill(self, ones): return fill(ones, self.r)
    def divisor(self, d): return self.small(d)   # 0 makes the result x
    def node(self, d):
        r = self.r
        if r.random() < .06: return compare(r.choice(["==?", "!=?"]), self.make(d), self.make(d))
        if r.random() < .02: return is_unknown(self.sized(self.make(d)))
        return super().node(d)
