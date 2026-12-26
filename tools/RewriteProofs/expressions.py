"""SystemVerilog expressions with their value as a Z3 term, written from IEEE 1800-2023 and not from VeloSim's code.

An expression E has a width and a sign of its own (11.6.1, 11.8.1). term(W, S) is its value where the context has W bits and
the sign S: operands that take their width from the context get both, all others are extended with S and their own sign.
Values are two-state: a select outside its variable and a division by zero give 0.
"""
import random, sys
import z3

EDGES = [1, 2, 7, 8, 9, 15, 16, 17, 31, 32, 33, 48, 63, 64, 65, 66, 95, 96, 127, 128, 129, 130, 191, 192, 193, 255, 256, 257]


def extend(x, w, signed):
    n = x.size()
    if w <= n: return x if w == n else z3.Extract(w - 1, 0, x)
    return z3.SignExt(w - n, x) if signed else z3.ZeroExt(w - n, x)


If, simplify = z3.If, z3.simplify
def truth(x): return x != 0
def is_case(x, value): return x == value
def number(value, w): return z3.BitVecVal(value, w)
def flat(x, w=None): return extend(x, w or x.size(), False)
def bit(c): return z3.If(c, z3.BitVecVal(1, 1), z3.BitVecVal(0, 1))


class E:
    def __init__(self, text, w, signed, term, parts=(), leaf=False):
        self.text, self.w, self.signed, self.make, self.parts, self.leaf = text, w, signed, term, parts, leaf

    def term(self, w=None, signed=None):
        """The value in a context. Without one, the expression determines its own width."""
        if w is None: w, signed = self.w, self.signed
        return self.make(w, signed)


def fixed(text, w, signed, value, parts=(), leaf=False):
    """An expression whose own width doesn't depend on the context. `value` gives its bits."""
    return E(text, w, signed, lambda W, S: extend(value(), W, S and signed), parts, leaf)


class Variable:
    """A variable or an input. `left` and `right` are the bounds of its range."""
    in_function = False   # a variable of a constant function
    def __init__(self, name, w, signed=False, left=None, right=0, term=None):
        self.name, self.w, self.signed = name, w, signed
        self.left, self.right = w - 1 if left is None else left, right
        self.term = z3.BitVec(name, w) if term is None else term

    def range(self): return f"[{self.left}:{self.right}]"
    def declare(self): return f"logic {'signed ' if self.signed else ''}{self.range()} {self.name}"
    def read(self): return fixed(self.name, self.w, self.signed, lambda: self.term, leaf=True)
    def down(self): return self.left >= self.right


class Constant:
    def __init__(self, w, signed, value, text): self.w, self.signed, self.value, self.text = w, signed, value, text


def constant(r, w=None):
    w = w or r.choice([1, 3, 4, 8, 12, 16, 31, 32, 33, 40, 63, 64, 65, 80, 128])
    signed = r.random() < .5
    value = r.choice([0, 1, (1 << w) - 1, 1 << (w - 1), (1 << (w - 1)) - 1, r.getrandbits(w), r.getrandbits(w), r.randrange(0, 9) % (1 << w)])
    if w == 32 and signed and value < 1 << 31 and r.random() < .5: text = str(value)
    else: text = f"{w}'{'s' if signed else ''}{r.choice('hb') if w < 20 else 'h'}"; text += format(value, "x" if text[-1] == "h" else "b")
    return fixed(text, w, signed, lambda: z3.BitVecVal(value, w), leaf=True)


def sized_number(w, value): return fixed(f"{w}'d{value}", w, False, lambda: z3.BitVecVal(value, w), leaf=True)


def fill(ones):
    """'0 and '1 take the width of their context. They are unsigned (5.7.1)."""
    return E("'1" if ones else "'0", 1, False, lambda W, S: z3.BitVecVal(-1 if ones else 0, W), leaf=True)


# ---- operators
def binary(op, a, b):
    w, signed = max(a.w, b.w), a.signed and b.signed
    def term(W, S):
        x, y = a.term(W, S), b.term(W, S)
        if op == "+": return x + y
        if op == "-": return x - y
        if op == "*": return x * y
        if op == "&": return x & y
        if op == "|": return x | y
        if op == "^": return x ^ y
        if op in ("~^", "^~"): return ~(x ^ y)
        zero = z3.BitVecVal(0, W)
        if op == "/": return z3.If(y == 0, zero, x / y if S else z3.UDiv(x, y))
        if op == "%": return z3.If(y == 0, zero, z3.SRem(x, y) if S else z3.URem(x, y))
        raise ValueError(op)
    return E(f"({a.text} {op} {b.text})", w, signed, term, (a, b))


def unary(op, a):
    return E(f"({op}{a.text})", a.w, a.signed, lambda W, S: {"-": lambda x: -x, "~": lambda x: ~x, "+": lambda x: x}[op](a.term(W, S)), (a,))


def shift(op, a, b):
    """The amount determines its own width and always counts as unsigned (11.4.10)."""
    def term(W, S):
        x, by = a.term(W, S), b.term()
        n = max(by.size(), W.bit_length() + 1)
        far = z3.UGE(extend(by, n, False), W)
        by = extend(by, W, False)   # enough bits for every amount below W
        near = {"<<": x << by, "<<<": x << by, ">>": z3.LShR(x, by), ">>>": x >> by if S else z3.LShR(x, by)}[op]
        beyond = z3.If(x < 0, z3.BitVecVal(-1, W), z3.BitVecVal(0, W)) if op == ">>>" and S else z3.BitVecVal(0, W)
        return z3.If(far, beyond, near)
    return E(f"({a.text} {op} {b.text})", a.w, a.signed, term, (a, b))


def compare(op, a, b):
    w, signed = max(a.w, b.w), a.signed and b.signed
    def value():
        x, y = a.term(w, signed), b.term(w, signed)
        return bit({"==": lambda: x == y, "!=": lambda: x != y, "===": lambda: x == y, "!==": lambda: x != y,
                    "<": lambda: x < y if signed else z3.ULT(x, y), "<=": lambda: x <= y if signed else z3.ULE(x, y),
                    ">": lambda: x > y if signed else z3.UGT(x, y), ">=": lambda: x >= y if signed else z3.UGE(x, y)}[op]())
    return fixed(f"({a.text} {op} {b.text})", 1, False, value, (a, b))


def logical(op, a, b=None):
    if op == "!": return fixed(f"(!{a.text})", 1, False, lambda: bit(a.term() == 0), (a,))
    def value():
        x, y = a.term() != 0, b.term() != 0
        return bit({"&&": z3.And(x, y), "||": z3.Or(x, y), "->": z3.Or(z3.Not(x), y), "<->": x == y}[op])
    return fixed(f"({a.text} {op} {b.text})", 1, False, value, (a, b))


def reduction(op, a):
    def value():
        x = a.term()
        if op in ("&", "~&"): return bit((x == -1) == (op == "&"))
        if op in ("|", "~|"): return bit((x != 0) == (op == "|"))
        out = z3.BitVecVal(0 if op == "^" else 1, 1)
        for i in range(a.w): out = out ^ z3.Extract(i, i, x)
        return out
    return fixed(f"({op}{a.text})", 1, False, value, (a,))


def choice(c, a, b):
    return E(f"({c.text} ? {a.text} : {b.text})", max(a.w, b.w), a.signed and b.signed,
             lambda W, S: z3.If(c.term() != 0, a.term(W, S), b.term(W, S)), (c, a, b))


def concat(*parts):
    return fixed("{" + ", ".join(p.text for p in parts) + "}", sum(p.w for p in parts), False,
                 lambda: z3.Concat(*[p.term() for p in parts]) if len(parts) > 1 else parts[0].term(), parts)


def repeat(n, a):
    return fixed(f"{{{n}{{{a.text}}}}}", n * a.w, False, lambda: z3.Concat(*[a.term()] * n) if n > 1 else a.term(), (a,))


def stored(a, w):
    """The value of a variable of w bits after `= a` (10.7): the variable's width counts for the operands, too."""
    return extend(a.term(max(w, a.w), a.signed), w, False)


# A cast gives what a variable of its size would hold (6.24.1): 9'(a + b) keeps the carry of two bytes.
def size_cast(w, a): return fixed(f"{w}'({a.text})", w, a.signed, lambda: stored(a, w), (a,))
def sign_cast(signed, a, system):
    name = ("$signed" if signed else "$unsigned") if system else ("signed'" if signed else "unsigned'")
    return fixed(f"{name}({a.text})", a.w, signed, lambda: a.term(), (a,))
def type_cast(name, w, signed, a): return fixed(f"{name}'({a.text})", w, signed, lambda: stored(a, w), (a,))


def inside(a, items):
    """Each item is an expression or a pair of bounds. Every comparison has its own width and sign (11.4.13)."""
    def value():
        found = []
        for item in items:
            if isinstance(item, tuple): found.append(z3.And(compare(">=", a, item[0]).term() == 1, compare("<=", a, item[1]).term() == 1))
            else: found.append(compare("==", a, item).term() == 1)
        return bit(z3.Or(found))
    texts = [f"[{i[0].text}:{i[1].text}]" if isinstance(i, tuple) else i.text for i in items]
    flat = [x for i in items for x in (i if isinstance(i, tuple) else (i,))]
    return fixed(f"({a.text} inside {{{', '.join(texts)}}})", 1, False, value, (a, *flat))


def counted(name, a):
    def value():
        x = a.term()
        n = z3.Sum([z3.ZeroExt(31, z3.Extract(i, i, x)) for i in range(a.w)]) if a.w > 1 else z3.ZeroExt(31, x)
        if name == "$countones": return n
        if name == "$onehot": return bit(z3.And(x != 0, x & (x - 1) == 0))
        if name == "$onehot0": return bit(x & (x - 1) == 0)
        less, out = x - 1, z3.BitVecVal(0, 32)   # $clog2
        for i in range(a.w): out = z3.If(z3.Extract(i, i, less) == 1, z3.BitVecVal(i + 1, 32), out)
        return z3.If(x == 0, z3.BitVecVal(0, 32), out)
    return fixed(f"{name}({a.text})", 1 if "hot" in name else 32, name in ("$countones", "$clog2"), value, (a,))


def power(a, n):
    """A constant exponent."""
    def term(W, S):
        x, out = a.term(W, S), z3.BitVecVal(1, W)
        for _ in range(n): out = out * x
        return out
    return E(f"({a.text} ** {n})", a.w, a.signed, term, (a,))


def power_of_two(w, b):
    """2 ** b, whose exponent counts as signed if it is. A negative one gives 0 (table 11-4)."""
    two = fixed(f"{w}'d2", w, False, lambda: z3.BitVecVal(2, w), leaf=True)
    def term(W, S):
        by = extend(b.term(), max(b.w, W) + 2, b.signed)
        return z3.If(z3.And(by >= 0, by < W), z3.BitVecVal(1, W) << extend(by, W, False), z3.BitVecVal(0, W))
    return E(f"({two.text} ** {b.text})", w, False, term, (b,))


# ---- selects
def at_place(value, lo, n):
    """n bits from bit `lo` on, a signed term. Bits outside are 0."""
    w = value.size()
    size = max(lo.size(), (w + 2 * n).bit_length() + 2) + 1
    lo = z3.SignExt(size - lo.size(), lo)
    padded = z3.ZeroExt(n, z3.Concat(value, z3.BitVecVal(0, n))) if n else value
    total = padded.size()
    wide = max(total, size)
    moved = z3.LShR(extend(padded, wide, False), extend(lo + n, wide, False))
    return z3.If(z3.And(lo > -n, lo < w), z3.Extract(n - 1, 0, moved), z3.BitVecVal(0, n))


def position(index, in_function=False):
    """The value of an index with a sign. VeloSim, like other simulators, takes a sum such as `i - 6` for negative although
    the number 6 makes it an unsigned one of 32 or 64 bits. By the standard such an index is far outside, and the
    front end takes it that way in constant functions."""
    return extend(index.term(), max(index.w, 34) + 4, index.signed or not in_function and index.w in (32, 64))


def place(v, index, n, kind):
    """The lowest bit of a select from variable v: v[i], v[i +: n] or v[i -: n] (11.5.1)."""
    i = position(index, v.in_function)
    low = i if kind != "-:" else i - (n - 1)
    high = low + (n - 1)
    return low - v.right if v.down() else v.right - high


def store(old, lo, bits):
    """`old` with the bits stored at a place. Bits outside are lost."""
    w, n = old.size(), bits.size()
    size = max(lo.size(), (w + 2 * n).bit_length() + 2, w + 2 * n)
    by = z3.SignExt(size - lo.size(), lo) + n
    put = lambda b: z3.Extract(n + w - 1, n, z3.ZeroExt(size - n, b) << by)
    mask = put(z3.BitVecVal(-1, n))
    return z3.If(z3.And(lo > -n, lo < w), (old & ~mask) | put(bits), old)


def select(v, index, n=1, kind="bit"):
    text = f"{v.name}[{index.text}]" if kind == "bit" else f"{v.name}[{index.text} {kind} {n}]"
    return fixed(text, n, False, lambda: at_place(v.term, place(v, index, n, kind), n), (index,))


def part(v, lo, n):
    """A constant part. `lo` counts from the lowest bit."""
    first, last = (v.right + lo + n - 1, v.right + lo) if v.down() else (v.right - lo - n + 1, v.right - lo)
    return fixed(f"{v.name}[{first}:{last}]", n, False, lambda: z3.Extract(lo + n - 1, lo, v.term), leaf=True)


def concat_part(c, lo, n):
    return fixed(f"{c.text}[{lo + n - 1}:{lo}]", n, False, lambda: z3.Extract(lo + n - 1, lo, c.term()), (c,))


class Packed:
    """A packed array of `count` elements, each of w bits."""
    def __init__(self, name, count, w, signed, up=False):
        self.name, self.count, self.w, self.signed, self.up = name, count, w, signed, up
        self.term = z3.BitVec(name, count * w)
    def declare(self):
        return f"logic {'signed ' if self.signed else ''}[{f'0:{self.count - 1}' if self.up else f'{self.count - 1}:0'}][{self.w - 1}:0] {self.name}"
    def read(self): return fixed(self.name, self.count * self.w, self.signed, lambda: self.term, leaf=True)
    def element(self, index, inner=None):
        i = position(index)
        k = self.count - 1 - i if self.up else i
        size = k.size() + 12
        def value():
            whole = z3.If(z3.And(k >= 0, k < self.count), at_place(self.term, z3.SignExt(12, k) * self.w, self.w), z3.BitVecVal(0, self.w))
            return whole if inner is None else z3.Extract(inner[1], inner[0], whole)
        # An element is unsigned, whatever the array is (7.4.1).
        if inner is None: return fixed(f"{self.name}[{index.text}]", self.w, False, value, (index,))
        return fixed(f"{self.name}[{index.text}][{inner[1]}:{inner[0]}]", inner[1] - inner[0] + 1, False, value, (index,))


class Record:
    """A packed structure. Fields: name, width and sign."""
    def __init__(self, name, fields, signed):
        self.name, self.fields, self.signed = name, fields, signed
        self.w = sum(w for _, w, _ in fields)
        self.term = z3.BitVec(name, self.w)
    def declare(self):
        body = " ".join(f"logic {'signed ' if s else ''}[{w - 1}:0] {n};" for n, w, s in self.fields)
        return f"struct packed {'signed ' if self.signed else ''}{{ {body} }} {self.name}"
    def read(self): return fixed(self.name, self.w, self.signed, lambda: self.term, leaf=True)
    def field(self, k):
        low = sum(w for _, w, _ in self.fields[k + 1:])
        name, w, signed = self.fields[k]
        return fixed(f"{self.name}.{name}", w, signed, lambda: z3.Extract(low + w - 1, low, self.term), leaf=True)


class Memory:
    """An unpacked array."""
    def __init__(self, name, count, w, signed, first=0):
        self.name, self.count, self.w, self.signed, self.first = name, count, w, signed, first
        self.terms = [z3.BitVec(f"{name}.{i}", w) for i in range(count)]
    def declare(self): return f"logic {'signed ' if self.signed else ''}[{self.w - 1}:0] {self.name} [{self.first}:{self.first + self.count - 1}]"
    def element(self, index):
        def value():
            i = extend(index.term(), max(index.w, 34) + 4, index.signed)
            out = z3.BitVecVal(0, self.w)
            for k, x in enumerate(self.terms): out = z3.If(i == k + self.first, x, out)
            return out
        return fixed(f"{self.name}[{index.text}]", self.w, self.signed, value, (index,))


# ---- random expressions
class Writer:
    def __init__(self, seed, inputs, widest=260):
        self.r = random.Random(seed)
        self.widest = widest
        self.kinds = sys.modules[type(self).__module__]   # two-state or four-state
        self.constant = False   # whether all inputs are constants
        self.vectors = [v for v in inputs if isinstance(v, Variable)]
        self.packed = [v for v in inputs if isinstance(v, Packed)]
        self.records = [v for v in inputs if isinstance(v, Record)]
        self.memories = [v for v in inputs if isinstance(v, Memory)]

    def fill(self, ones): return fill(ones)
    def leaf(self):
        r, k = self.r, self.r.random()
        if not self.vectors: return self.fill(k < .07) if k < .1 else self.kinds.constant(r)
        if k < .16: return self.kinds.constant(r)
        if k < .20: return self.fill(r.random() < .7)
        if k < .28 and self.packed: return r.choice(self.packed).read()
        if k < .38 and self.records:
            v = r.choice(self.records)
            return v.read() if r.random() < .2 else v.field(r.randrange(len(v.fields)))
        if k < .52:
            v = r.choice(self.vectors)
            n = r.randint(1, v.w)
            if v.w > 1: return self.kinds.part(v, r.randint(0, v.w - n), n)
        return r.choice(self.vectors).read()

    def index(self, depth):
        """An index that often is inside the variable, and sometimes far outside."""
        r = self.r
        e = self.make(depth)
        if r.random() < .5 and e.w > 7: return self.kinds.size_cast(r.randint(2, 7), e)
        return e

    def small(self, depth, w=8):
        e = self.make(depth)
        return e if e.w <= w else self.kinds.size_cast(self.r.randint(2, w), e)

    def make(self, depth):
        for _ in range(50):
            e = self.leaf() if depth <= 0 or self.r.random() < .08 else self.node(depth - 1)
            if e is not None and e.w <= self.widest: return e
        return self.leaf()

    def sized(self, e):
        """A concatenation takes no numbers without a size."""
        return e if not e.text.startswith("'") and not e.text.isdigit() else self.r.choice(self.vectors).read() if self.vectors else self.kinds.size_cast(self.r.choice(EDGES[:12]), e)

    def divisor(self, d):
        """A constant quotient of 0 would be X, which has no two-state value."""
        e = self.small(d)
        return e if self.vectors and not self.constant else self.kinds.binary("|", e, self.kinds.sized_number(3, 1))

    def node(self, d):
        r = self.r
        kind = r.choice("binary binary binary shift shift shift unary compare compare logical reduction choice choice concat concat repeat "
                        "size size sign sign type inside count power two select select select part packed packed memory memory divide concat_part".split())
        make = lambda: self.make(d)
        if kind == "binary": return self.kinds.binary(r.choice(["+", "-", "&", "|", "^", "~^", "+", "-"] + ["*"] * (r.random() < .3)), make(), make())
        if kind == "divide": return self.kinds.size_cast(8, self.kinds.binary(r.choice("/%"), self.small(d), self.divisor(d)))   # Z3 can't do long ones
        if kind == "shift": return self.kinds.shift(r.choice(["<<", ">>", ">>>", ">>>", "<<<"]), make(), make())
        if kind == "unary": return self.kinds.unary(r.choice("-~~+"), make())
        if kind == "compare": return self.kinds.compare(r.choice(["==", "!=", "<", "<=", ">", ">=", "===", "!=="]), make(), make())
        if kind == "logical":
            op = r.choice(["!", "&&", "||", "->", "<->"])
            return self.kinds.logical(op, make(), None if op == "!" else make())
        if kind == "reduction": return self.kinds.reduction(r.choice(["&", "|", "^", "~&", "~|", "~^"]), make())
        if kind == "choice": return self.kinds.choice(make(), make(), make())
        if kind == "concat": return self.kinds.concat(*[self.sized(make()) for _ in range(r.randint(1, 4))])
        if kind == "repeat": return self.kinds.repeat(r.choice([1, 2, 3, 4, 5, 8, 16]), self.sized(make()))
        if kind == "size": return self.kinds.size_cast(r.choice(EDGES), make())
        if kind == "sign": return self.kinds.sign_cast(r.random() < .7, make(), r.random() < .6)
        if kind == "type": return self.kinds.type_cast(*r.choice([("int", 32, True), ("byte", 8, True), ("shortint", 16, True), ("longint", 64, True), ("bit", 1, False),
                                                       ("integer", 32, True), ("logic", 1, False)]), make())
        if kind == "inside": return self.kinds.inside(make(), [(make(), make()) if r.random() < .4 else make() for _ in range(r.randint(1, 3))])
        if kind == "count": return self.kinds.counted(r.choice(["$countones", "$onehot", "$onehot0", "$clog2"]), self.sized(self.small(d, 64) if r.random() < .8 else make()))
        if kind == "power": return self.kinds.power(self.small(d, 16), r.randint(0, 3))
        if kind == "two": return self.kinds.power_of_two(r.choice([4, 8, 32, 33, 64, 65, 100]), self.small(d))
        if kind == "select" and self.vectors:
            v = r.choice(self.vectors)
            how = r.choice(["bit", "+:", "-:"])
            return self.kinds.select(v, self.sized(self.index(d)), 1 if how == "bit" else r.randint(1, v.w), how)
        if kind == "part": return self.leaf()
        if kind == "concat_part":
            c = self.kinds.concat(*[self.sized(make()) for _ in range(r.randint(2, 3))])
            n = r.randint(1, c.w)
            return self.kinds.concat_part(c, r.randint(0, c.w - n), n)
        if kind == "packed" and self.packed:
            v = r.choice(self.packed)
            i = self.sized(self.index(d))
            if r.random() < .4:
                lo = r.randrange(v.w)
                return v.element(i, (lo, r.randint(lo, v.w - 1)))
            return v.element(i)
        if kind == "memory" and self.memories: return r.choice(self.memories).element(self.sized(self.index(d)))
        return None
