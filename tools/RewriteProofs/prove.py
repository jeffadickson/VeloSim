#!/usr/bin/env python3
"""Proves that the C++ which VeloSim generates for SystemVerilog expressions gives the value that IEEE 1800-2023 defines, for
every value of the inputs, or finds inputs for which it doesn't. See README.md.
"""
import argparse, collections, contextlib, io, multiprocessing, os, random, re, subprocess, sys, tempfile, time
from pathlib import Path
import z3
import expressions as sv
import llvm_ir

ROOT = Path(os.environ.get("VELOSIM_SOURCE") or Path(__file__).resolve().parents[2])
CXX = os.environ.get("CXX", "clang++-19")
VFE, READER = os.environ.get("VFE", ""), os.environ.get("READER", "")
FRONT_END = [os.environ.get("DOTNET", "dotnet"), VFE] if VFE.endswith(".dll") else [VFE]
# One function without loops, so that every path ends. The compiler's own vectors would only make the terms longer.
FLAGS = ["-std=c++20", "-O2", "-fno-vectorize", "-fno-slp-vectorize", "-fno-stack-protector", "-w", "-mllvm", "-inline-threshold=1000000",
         "-mllvm", "-unroll-threshold=1000000"]


HEADER = []   # the runtime's headers, compiled once


def compile_header(folder):
    (folder / "all.h").write_text('#include "velosim_verilated.hpp"\n')
    code, out = sh([CXX, *FLAGS, f"-I{ROOT / 'native/compiler'}", "-x", "c++-header", "all.h", "-o", "all.pch"], folder)
    if code: sys.exit("compiling the headers failed:\n" + out[-2000:])
    HEADER[:] = ["-include-pch", folder / "all.pch"]


class Output:
    """A signal that the model calculates, and its value by the standard. `about` is the expression it came from."""
    def __init__(self, name, w, signed, code, term, about=None):
        self.name, self.w, self.signed, self.code, self.term, self.about = name, w, signed, code, term, about


def assigned(name, e, w, signed=False, style="assign"):
    code = f"  assign {name} = {e.text};" if style == "assign" else f"  always_comb {name} = {e.text};"
    return Output(name, w, signed, code, sv.stored(e, w), e)


def module(inputs, outputs, wires=()):
    ports = [f"  input {v.declare()}" for v in inputs] + [f"  output logic {'signed ' if o.signed else ''}[{o.w - 1}:0] {o.name}" for o in outputs]
    return "module t(\n" + ",\n".join(ports) + ");\n" + "".join(f"  {v.declare()};\n{code}\n" for v, code in wires) + "\n".join(o.code for o in outputs) + "\nendmodule\n"


def sh(command, folder, seconds=120):
    try: p = subprocess.run([str(c) for c in command], cwd=folder, capture_output=True, text=True, errors="replace", timeout=seconds)
    except subprocess.TimeoutExpired: return -99, "TIMEOUT"
    return p.returncode, p.stdout + p.stderr


class Refused(Exception):
    pass


def generated(folder, inputs, outputs, text, options=()):
    """The Z3 term that the generated C++ stores in each output."""
    folder = Path(folder)
    (folder / "t.sv").write_text(text)
    code, out = sh([*FRONT_END, "--no-skip-identical", "--single-unit", "--uhdm", "s.uhdm", "--top-module", "t", "t.sv"], folder)
    if code: raise Refused("front end: " + (out.strip().splitlines() or [str(code)])[-1][:300] if code > 0 else f"front end crashed: {out[-300:]}")
    (folder / "Vt.h").unlink(missing_ok=True)
    code, out = sh([READER, "s.uhdm", "Vt.h", "--settle-reads", *options], folder)
    if code: raise Refused(("generator: " if code > 0 else "generator crashed: ") + out.strip()[-300:])
    header = (folder / "Vt.h").read_text()
    member = {x.name: x.name for x in [*inputs, *outputs]}
    for v in inputs:   # the model adds a number to the name of an unpacked array
        if isinstance(v, sv.Memory): member[v.name] = (re.findall(rf"^  std::array<.*> (a\d+_{v.name})\{{\}};", header, re.M) or [v.name])[0]
    wires = re.findall(r"^  [\w:]+(?:<\d+>)? (s\d+_\w+)(?: = 0|\{\});", header, re.M)
    (folder / "proof.cpp").write_text('#include "Vt.h"\n#include <cstddef>\ntemplate <class M> static void settle(M& m) { if constexpr (requires { m._settle_plain(~0ULL); }) m._settle_plain(~0ULL); }\nextern "C" {\n' + "".join(
        f"extern const unsigned long at_{n}, size_{n}; const unsigned long at_{n} = offsetof(Vt, {c}), size_{n} = sizeof(Vt::{c});\n" for n, c in [*member.items(), *((x, x) for x in wires)]) +
        "void proof(Vt* m) { m->init_static(); settle(*m); }\n}\n")
    code, out = sh([CXX, *FLAGS, "-I.", f"-I{ROOT / 'native/compiler'}", *HEADER, "-S", "-emit-llvm", "proof.cpp", "-o", "proof.ll"], folder, 300)
    if code: raise Refused("bad C++: " + (re.findall(r"error: .*", out) or [out[-300:]])[0])
    ir = (folder / "proof.ll").read_text()
    at = {m[1]: int(m[2]) for m in re.finditer(r"^@((?:at|size)_\w+) = [^\n]*?constant i64 (\d+)", ir, re.M)}
    memory = {}
    for v in inputs:
        terms = v.terms if isinstance(v, sv.Memory) else [v.term]
        n = at[f"size_{v.name}"] // len(terms)
        for k, x in enumerate(terms): put_input(memory, at[f"at_{v.name}"] + k * n, x, n)
    function = llvm_ir.Function(ir, "proof")
    after = function.run(memory, [(at[f"at_{x}"], at[f"at_{x}"] + at[f"size_{x}"]) for x in [*member, *wires]])
    if function.stray:
        solver = z3.SolverFor("QF_BV")
        solver.set("timeout", 5000)
        solver.add(z3.simplify(z3.Or(function.stray)))
        if solver.check() != z3.unsat: raise llvm_ir.Unsupported("a store that may miss its variable")
    machine = llvm_ir.Function.__new__(llvm_ir.Function)
    machine.unknowns = 10 ** 9
    return {o.name: machine.bytes_at({"model": after}, "model", at[f"at_{o.name}"], 8 * ((o.w + 63) // 64) if o.w > 64 else at[f"size_{o.name}"]) for o in outputs}


def put_input(memory, at, term, n):
    """An input fills its place, with zeros above its bits. A long one is put there in words, as the code reads it."""
    whole = z3.ZeroExt(8 * n - term.size(), term) if 8 * n > term.size() else term
    if n <= 8: return llvm_ir.Function.put(memory, at, whole, n)
    for i in range(0, n, 8): llvm_ir.Function.put(memory, at + i, z3.simplify(z3.Extract(8 * i + 63, 8 * i, whole)), 8)


def compare(o, found, seconds, patience=0):
    """("proved" | "wrong" | "undecided", inputs)"""
    wanted = sv.extend(o.term, found.size(), False)
    differ = z3.simplify(found != wanted)
    if z3.is_false(differ): return "proved", None
    solver = z3.SolverFor("QF_BV")
    solver.set("timeout", int(seconds * 1000))
    solver.add(differ)
    answer = solver.check()
    if answer == z3.unsat: return "proved", None
    if answer == z3.sat:
        model = solver.model()
        return "wrong", {str(d): model[d].as_long() for d in model.decls()}
    # Too hard for a quick answer. A few values may still show a difference.
    r = random.Random(1)
    variables = [v for v in z3util_vars(differ)]
    for _ in range(100):
        row = [(v, z3.BitVecVal(r.choice([0, -1, 1, 1 << (v.size() - 1), r.getrandbits(v.size())]), v.size())) for v in variables]
        if z3.is_true(z3.simplify(z3.substitute(differ, row))): return "wrong", {str(v): x.as_long() for v, x in row}
    return patient(o, found, wanted, patience) if patience else ("undecided", None)


def patient(o, found, wanted, seconds):
    """Proves one bit after the other, each with what is proved about the lower ones, and shares the time among them. Bitwuzla,
    if it is installed (pip install bitwuzla), then tries what is left as a whole: it is faster at sums and shifts of wide values."""
    end, open_bits = time.time() + seconds, []
    known = z3.SolverFor("QF_BV")
    for bit in range(found.size()):
        a, b = (z3.simplify(z3.Extract(bit, bit, x)) for x in (found, wanted))
        if a.eq(b): continue
        known.set("timeout", max(1000, int(1000 * (end - time.time()) / (found.size() - bit))))
        answer = known.check(a != b)
        if answer == z3.unsat: known.add(a == b)
        elif answer == z3.sat: return "wrong", {str(d): known.model()[d].as_long() for d in known.model().decls()}
        else: open_bits.append(bit)
        if time.time() > end or len(open_bits) > 4: break
    else:
        if not open_bits: return "proved", None
    try: import bitwuzla
    except ImportError: return "undecided", None
    text = z3.Solver()
    text.add(found != wanted)
    script = re.sub(r"\b(bv[us]?(?:div|rem|mod))_i\b", r"\1", text.to_smt2()).replace("(check-sat)", "")   # Z3's names where the divisor isn't 0
    options = bitwuzla.Options()
    options.set(bitwuzla.Option.TIME_LIMIT_PER, int(1000 * seconds))
    options.set(bitwuzla.Option.PRODUCE_MODELS, True)
    parser = bitwuzla.Parser(bitwuzla.TermManager(), options)
    with contextlib.redirect_stdout(io.StringIO()):
        parser.parse("(set-logic QF_BV)\n" + script, True, False)
        answer = parser.bitwuzla().check_sat()
    if answer == bitwuzla.Result.UNSAT: return "proved", None
    return ("wrong", {"found by": "Bitwuzla, no inputs"}) if answer == bitwuzla.Result.SAT else ("undecided", None)


def z3util_vars(term):
    seen, found, stack = set(), {}, [term]
    while stack:
        x = stack.pop()
        if x.get_id() in seen: continue
        seen.add(x.get_id())
        if z3.is_const(x) and x.decl().kind() == z3.Z3_OP_UNINTERPRETED: found[str(x)] = x
        stack.extend(x.children())
    return found.values()


# ---- designs
def some_inputs(r):
    vectors = []
    for i in range(6):
        w = r.choice(sv.EDGES if i % 2 else [w for w in sv.EDGES if w <= 33])
        first = r.choice([0, 0, 0, 3, 64])
        up = r.random() < .2
        vectors.append(sv.Variable("abcdef"[i], w, i % 3 != 0, first if up else first + w - 1, first + w - 1 if up else first))
    fields = lambda: [(f"f{k}", r.choice([1, 3, 8, 13, 32, 40, 64]), r.random() < .5) for k in range(r.randint(2, 4))]
    return [*vectors, sv.Packed("p", r.choice([2, 3, 4, 8]), r.choice([1, 5, 8, 16, 33]), r.random() < .5, r.random() < .3),
            sv.Record("s", fields(), r.random() < .3), sv.Record("u", fields(), False),
            sv.Memory("m", r.choice([3, 4, 8]), r.choice([1, 7, 8, 24, 64, 70]), r.random() < .5, r.choice([0, 0, 2]))]


def random_design(seed, count, depth, wires=True):
    r = random.Random(seed)
    inputs = some_inputs(r)
    writer = sv.Writer(seed + 1, inputs, 200)
    between = []
    if wires:   # The generator folds wires into the logic that reads them
        for k in range(max(1, count // 6)):
            e = writer.make(r.randint(1, 2))
            v = sv.Variable(f"w{k}", r.choice([e.w, e.w, r.choice(sv.EDGES)]), r.random() < .5)
            v.term = sv.stored(e, v.w)
            between.append((v, f"  assign {v.name} = {e.text};"))
            writer.vectors.append(v)
    outputs = []
    for k in range(count):
        e = writer.make(r.randint(1, depth))
        w = r.choice([e.w, r.choice(sv.EDGES), r.choice(sv.EDGES)])
        style = r.choice(["assign", "assign", "always_comb", "steps", "places"]) if wires else "assign"
        if style in ("assign", "always_comb"): outputs.append(assigned(f"y{k}", e, w, r.random() < .3, style))
        else: outputs.append(block(r, writer, f"y{k}", w, e, style))
    return inputs, outputs, between


def block(r, writer, name, w, e, style):
    """An always_comb block with an if, a case, or stores to parts."""
    target = sv.Variable(name, w)
    value = lambda x: sv.stored(x, w)
    lines, term = [f"    {name} = {e.text};"], value(e)
    if style == "steps":
        c, x = writer.make(1), writer.make(2)
        lines += [f"    if ({c.text}) {name} = {x.text};"]
        term = z3.If(c.term() != 0, value(x), term)
        on = writer.small(1, 3)
        key, y = r.randrange(4), writer.make(2)
        lines += [f"    case ({on.text})", f"      3'd{key}: {name} = {y.text};", "      default: ;", "    endcase"]
        cw = max(3, on.w)
        term = z3.If(sv.extend(on.term(cw, False), cw, False) == key, value(y), term)
    else:
        for _ in range(r.randint(1, 3)):
            n, how = r.randint(1, w), r.choice(["bit", "+:", "-:"])
            if how == "bit": n = 1
            i, x = writer.sized(writer.index(1)), writer.make(2)
            lo = sv.place(target, i, n, how)
            size = max(lo.size(), (w + 2 * n).bit_length() + 2, w + 2 * n)
            by = z3.SignExt(size - lo.size(), lo) + n
            bits = sv.stored(x, n)
            put = lambda b: z3.Extract(n + w - 1, n, z3.ZeroExt(size - n, b) << by)
            mask = put(z3.BitVecVal(-1, n))
            term = z3.If(z3.And(lo > -n, lo < w), (term & ~mask) | put(bits), term)
            lines.append(f"    {name}[{i.text}{'' if how == 'bit' else f' {how} {n}'}] = {x.text};")
    return Output(name, w, False, "  always_comb begin\n" + "\n".join(lines) + "\n  end", z3.simplify(term))


def constant_design(seed, count):
    """Expressions of constants, as values of parameters, as indices and as conditions of generate blocks. The front end works them out."""
    r = random.Random(seed)
    inputs = some_inputs(r)
    writer = sv.Writer(seed + 1, inputs, 200)
    numbers = sv.Writer(seed + 2, [], 130)
    vectors = [v for v in inputs if isinstance(v, sv.Variable)]
    outputs = []
    for k in range(count):
        e = numbers.make(r.randint(0, 3))
        name, w = f"y{k}", r.choice([e.w, *r.choices(sv.EDGES, k=2)])
        how = r.choice(["typed", "untyped", "index", "packed", "memory", "generate", "part"])
        if how == "typed":
            pw, signed = r.choice(sv.EDGES), r.random() < .5
            value = sv.fixed(f"P{k}", pw, signed, lambda e=e, pw=pw: sv.stored(e, pw))
            o = assigned(name, value, w)
            o.code = f"  localparam logic {'signed ' if signed else ''}[{pw - 1}:0] P{k} = {e.text};\n{o.code}"
        elif how == "untyped":   # it takes the width and sign of the value (6.20.2)
            o = assigned(name, sv.fixed(f"P{k}", e.w, e.signed, lambda e=e: e.term()), w)
            o.code = f"  localparam P{k} = {e.text};\n{o.code}"
        elif how == "index": o = assigned(name, sv.select(r.choice(vectors), numbers.sized(e)), w)
        elif how == "packed": o = assigned(name, writer.packed[0].element(numbers.sized(e)), w)
        elif how == "memory": o = assigned(name, writer.memories[0].element(numbers.sized(e)), w)
        elif how == "part":
            v = r.choice(vectors)
            o = assigned(name, sv.select(v, numbers.sized(e), r.randint(1, v.w), r.choice(["+:", "-:"])), w)
        else:
            a, b = r.sample(vectors, 2)
            o = assigned(name, a.read(), w)
            other = assigned(name, b.read(), w)
            o.code = f"  if ({e.text}) begin\n  {o.code}\n  end else begin\n  {other.code}\n  end"
            o.term = z3.simplify(z3.If(e.term() != 0, o.term, other.term))
        outputs.append(o)
    return inputs, outputs, []


def table_designs():
    """Every operator at pairs of widths around the sizes of C++ types and words, with every combination of signs."""
    widths = [1, 7, 8, 31, 32, 33, 63, 64, 65, 127, 128, 129]
    inputs, outputs = [], []
    for w in widths:
        for signed in (False, True): inputs.append(sv.Variable(f"{'s' if signed else 'u'}{w}", w, signed))
    by = {(v.w, v.signed): v.read() for v in inputs}
    for wa in widths:
        for wb in widths:
            for signs in ((False, False), (True, False), (False, True), (True, True)):
                a, b = by[wa, signs[0]], by[wb, signs[1]]
                small = max(wa, wb) <= 8
                made = [sv.binary(op, a, b) for op in ("+", "-", "&", "^", "~^") + ("*", "/", "%") * small] + \
                       [sv.shift(op, a, b) for op in ("<<", ">>", ">>>")] + [sv.compare(op, a, b) for op in ("==", "<", ">=")] + \
                       [sv.choice(by[1, False], a, b), sv.concat(a, b)]
                for e in made:
                    for w in (e.w, max(wa, wb) + 5, 130):
                        outputs.append((e, w))
    names = {v.name: v for v in inputs}
    for i in range(0, len(outputs), 150):
        rows = [assigned(f"y{k}", e, w) for k, (e, w) in enumerate(outputs[i:i + 150])]
        used = set(re.findall(r"\b[su]\d+\b", " ".join(o.about.text for o in rows)))
        yield [names[n] for n in sorted(used)], rows, []


def examine(job):
    """Proves one design. Returns rows: result, code, module text, inputs."""
    kind, seed, options = job
    if kind == "table": inputs, outputs, wires = next(d for i, d in enumerate(table_designs()) if i == seed)
    elif kind == "constants": inputs, outputs, wires = constant_design(seed, options.count)
    else: inputs, outputs, wires = random_design(seed, options.count, options.depth, kind == "random")
    rows = []
    def attempt(outputs):
        text = module(inputs, outputs, wires)
        try:
            with tempfile.TemporaryDirectory(prefix="proof-") as folder: found = generated(folder, inputs, outputs, text, options.option)
        except (Refused, llvm_ir.Unsupported) as e:
            if len(outputs) == 1:
                rows.append(("refused" if isinstance(e, Refused) else "not read", str(e), text, None))
                return
            half = len(outputs) // 2
            attempt(outputs[:half])
            attempt(outputs[half:])
            return
        for o in outputs:
            result, values = compare(o, found[o.name], options.seconds, options.patience)
            rows.append((result, o.code.strip(), module(inputs, [o], wires) if result != "proved" else "", values))
    attempt(outputs)
    return job[:2], rows


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--table", action="store_true", help="every operator at pairs of widths, instead of random expressions")
    p.add_argument("--constants", action="store_true", help="expressions of constants, which the front end works out")
    p.add_argument("--first", type=int, default=1)
    p.add_argument("--designs", type=int, default=40)
    p.add_argument("--count", type=int, default=30, help="outputs per design")
    p.add_argument("--depth", type=int, default=3)
    p.add_argument("--plain", action="store_true", help="only `assign`, without wires and blocks")
    p.add_argument("--seconds", type=float, default=3, help="for each proof")
    p.add_argument("--patience", type=float, default=0, help="more seconds for each proof that takes longer than --seconds")
    p.add_argument("--jobs", type=int, default=os.cpu_count())
    p.add_argument("--option", action="append", default=[], help="an option for the generator")
    p.add_argument("--out", default="proofs", help="a folder for the designs that fail")
    o = p.parse_args()
    if o.table: jobs = [("table", i, o) for i, _ in enumerate(table_designs())]
    else: jobs = [("constants" if o.constants else "plain" if o.plain else "random", s, o) for s in range(o.first, o.first + o.designs)]
    out = Path(o.out)
    out.mkdir(parents=True, exist_ok=True)
    count, start, why = collections.Counter(), time.time(), collections.Counter()
    with tempfile.TemporaryDirectory(prefix="proof-headers-") as folder:
        compile_header(Path(folder))
        with multiprocessing.get_context("fork").Pool(o.jobs, maxtasksperchild=8) as pool:
            for (kind, seed), rows in pool.imap_unordered(examine, jobs):
                for k, (result, code, text, values) in enumerate(rows):
                    count[result] += 1
                    if result in ("refused", "not read"): why[f"{result}: {code[:160]}"] += 1
                    if result == "proved": continue
                    name = f"{result.replace(' ', '-')}-{kind}-{seed}-{k}"
                    (out / f"{name}.sv").write_text(f"// {result}: {code if result.startswith(('ref', 'not')) else values}\n{text}")
                    if result == "wrong": print(f"WRONG {name}: {code[:400]}\n   inputs {values}", flush=True)
    for reason, n in why.most_common(15): print(f"{n:5} {reason}")
    print(f"{sum(count.values())} results in {time.time() - start:.0f} s: " + ", ".join(f"{n} {k}" for k, n in count.most_common()))
    sys.exit(1 if count["wrong"] else 0)


if __name__ == "__main__":
    main()
