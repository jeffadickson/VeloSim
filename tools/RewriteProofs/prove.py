#!/usr/bin/env python3
"""Proves that the C++ which VeloSim generates for SystemVerilog expressions gives the value that IEEE 1800-2023 defines, for
every value of the inputs, or finds inputs for which it doesn't. See README.md.
"""
import argparse, collections, contextlib, io, multiprocessing, os, random, re, subprocess, sys, tempfile, time
from pathlib import Path
import z3
import expressions as sv   # replaced by four_state with --four-state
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
    four = four_state_mode()
    code, out = sh([READER, "s.uhdm", "Vt.h", *(["--four-state"] if four else []), "--settle-reads", *options], folder)
    if code: raise Refused(("generator: " if code > 0 else "generator crashed: ") + out.strip()[-300:])
    header = (folder / "Vt.h").read_text()
    settle = "m->init_static(); settle(*m);"
    if four:   # one round of its loop, which goes on until nothing changes
        round_ = re.search(r"\n  void settle\(\) \{\n    for \([^\n]*\n(?:      if \(_it [^\n]*\n)?(.*?)\n      bool _c = false;", header, re.S)[1]
        header = header.replace("\n  void settle() {", "\n  void one_round() {\n" + round_ + "\n  }\n  void settle() {", 1)
        # Unpacked arrays are on the heap. Here they are part of the model, read by the same code.
        sizes = dict(re.findall(r"\b(a\d+_\w+)\.assign\((\d+),", header))
        header = re.sub(r"\n  std::vector<(vsim_rt::Lv<\d+>)> (a\d+_\w+);", lambda m: f"\n  vsim_rt::Fixed<{m[1]}, {sizes[m[2]]}> {m[2]};", header)
        read = re.search(r"template <unsigned EW> Lv<EW> lv_ard\(.*?\n\}\n", (ROOT / "native/compiler/velosim_lv.hpp").read_text(), re.S)[0]
        read = read.replace("<unsigned EW>", "<unsigned EW, size_t N>").replace("std::vector<Lv<EW>>", "Fixed<Lv<EW>, N>")
        header = header.replace("\nstruct Vt {", "\nnamespace vsim_rt {\ntemplate <class T, size_t N> struct Fixed : std::array<T, N> { void assign(size_t, const T& x) { this->fill(x); } };\n" + read + "}\nstruct Vt {", 1)
        (folder / "Vt.h").write_text(header)
        settle = "m->one_round();"
    member = {x.name: x.name for x in [*inputs, *outputs]}
    for v in inputs:   # the model adds a number to the name of an unpacked array
        if isinstance(v, sv.Memory): member[v.name] = (re.findall(rf"^  (?:std::array|vsim_rt::Fixed)<.*> (a\d+_{v.name})(?:\{{\}})?;", header, re.M) or [v.name])[0]
    wires = re.findall(r"^  [\w:]+(?:<\d+>)? (s\d+_\w+)(?: = [^;\n]+|\{\});", header, re.M)
    (folder / "proof.cpp").write_text('#include "Vt.h"\n#include <cstddef>\ntemplate <class M> static void settle(M& m) { if constexpr (requires { m._settle_plain(~0ULL); }) m._settle_plain(~0ULL); }\nextern "C" {\n' + "".join(
        f"extern const unsigned long at_{n}, size_{n}; const unsigned long at_{n} = offsetof(Vt, {c}), size_{n} = sizeof(Vt::{c});\n" for n, c in [*member.items(), *((x, x) for x in wires)]) +
        "void proof(Vt* m) { " + settle + " }\n}\n")
    code, out = sh([CXX, *FLAGS, "-I.", f"-I{ROOT / 'native/compiler'}", *HEADER, "-S", "-emit-llvm", "proof.cpp", "-o", "proof.ll"], folder, 300)
    if code: raise Refused("bad C++: " + (re.findall(r"error: .*", out) or [out[-300:]])[0])
    ir = (folder / "proof.ll").read_text()
    at = {m[1]: int(m[2]) for m in re.finditer(r"^@((?:at|size)_\w+) = [^\n]*?constant i64 (\d+)", ir, re.M)}
    memory = {}
    for v in inputs:
        terms = v.terms if isinstance(v, sv.Memory) else [v.term]
        n = at[f"size_{v.name}"] // len(terms)
        for k, x in enumerate(terms):
            planes = [x.a, x.b] if four else [x]   # each has half of the place
            for i, plane in enumerate(planes): put_input(memory, at[f"at_{v.name}"] + k * n + i * n // 2, plane, n // len(planes))
    function = llvm_ir.Function(ir, "proof")
    after = function.run(memory, [(at[f"at_{x}"], at[f"at_{x}"] + at[f"size_{x}"]) for x in [*member, *wires]])
    if function.stray:
        solver = z3.SolverFor("QF_BV")
        solver.set("timeout", 5000)
        solver.add(z3.simplify(z3.Or(function.stray)))
        if solver.check() != z3.unsat: raise llvm_ir.Unsupported("a store that may miss its variable")
    machine = llvm_ir.Function.__new__(llvm_ir.Function)
    machine.unknowns = 10 ** 9
    return {o.name: machine.bytes_at({"model": after}, "model", at[f"at_{o.name}"], 8 * ((o.w + 63) // 64) if o.w > 64 and not four else at[f"size_{o.name}"]) for o in outputs}


def four_state_mode(): return sv.__name__ == "four_state"


def put_input(memory, at, term, n):
    """An input fills its place, with zeros above its bits. A long one is put there in words, as the code reads it."""
    whole = z3.ZeroExt(8 * n - term.size(), term) if 8 * n > term.size() else term
    if n <= 8: return llvm_ir.Function.put(memory, at, whole, n)
    for i in range(0, n, 8): llvm_ir.Function.put(memory, at + i, z3.simplify(z3.Extract(8 * i + 63, 8 * i, whole)), 8)


def replay(inputs, o, wires, values, options=()):
    """Runs the model with the inputs of a wrong result. True if it gives another value than the standard, and its value."""
    four = four_state_mode()
    with tempfile.TemporaryDirectory(prefix="replay-") as folder:
        folder = Path(folder)
        try: generated(folder, inputs, [o], module(inputs, [o], wires), options)
        except llvm_ir.Unsupported: pass
        code = (folder / "proof.cpp").read_text()
        lines, known = [], []
        for v in inputs:
            terms = v.terms if isinstance(v, sv.Memory) else [v.term]
            for k, x in enumerate(terms):
                planes = [x.a, x.b] if four else [x]
                for i, plane in enumerate(planes):
                    value = values.get(str(plane), 0)
                    known.append((plane, z3.BitVecVal(value, plane.size())))
                    place = f"at_{v.name} + size_{v.name} / {len(terms)} * {k} + size_{v.name} / {len(terms) * len(planes)} * {i}"
                    data = ", ".join(str(b) for b in value.to_bytes((plane.size() + 7) // 8, "little"))
                    lines.append(f"  {{ const unsigned char b[] = {{{data}}}; std::memcpy(p + {place}, b, sizeof b); }}\n")
        code += "#include <cstring>\n#include <cstdio>\nint main() {\n  static Vt m;\n  auto* p = reinterpret_cast<unsigned char*>(&m);\n" + "".join(lines) + \
            f'  proof(&m);\n  for (unsigned long i = 0; i < size_{o.name}; ++i) std::printf("%02x", p[at_{o.name} + i]);\n}}\n'
        (folder / "replay.cpp").write_text(code)
        status, out = sh([CXX, "-std=c++20", "-O1", "-w", "-I.", f"-I{ROOT / 'native/compiler'}", "replay.cpp", "-o", "replay"], folder, 300)
        if status: return None, "the replay doesn't compile: " + out[-300:]
        status, out = sh([folder / "replay"], folder)
        if status: return None, f"the replay stopped with {status}"
        given = int.from_bytes(bytes.fromhex(out.strip()), "little")
        wanted = z3.simplify(z3.substitute(sv.flat(o.term, len(out.strip()) * 4 // (2 if four else 1)), *known)).as_long()
        return given != wanted, f"gives {given:#x}, should be {wanted:#x}"


def compare(o, found, seconds, patience=0):
    """("proved" | "wrong" | "undecided", inputs)"""
    wanted = sv.flat(o.term, found.size() // (1 if z3.is_expr(o.term) else 2))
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


def store_parts(r, writer, target, term):
    """One to three stores to parts of a variable. Returns the lines and the new value."""
    lines = []
    for _ in range(r.randint(1, 3)):
        n, how = r.randint(1, target.w), r.choice(["bit", "+:", "-:"])
        if how == "bit": n = 1
        i, x = writer.sized(writer.index(1)), writer.make(2)
        term = sv.store(term, sv.place(target, i, n, how), sv.stored(x, n))
        lines.append(f"    {target.name}[{i.text}{'' if how == 'bit' else f' {how} {n}'}] = {x.text};")
    return lines, term


def block(r, writer, name, w, e, style, start=None):
    """An always_comb block with an if, a case, or stores to parts. With a start value, nothing is stored first."""
    target = sv.Variable(name, w)
    target.in_function = getattr(writer, "constant", False)
    value = lambda x: sv.stored(x, w)
    lines, term = ([f"    {name} = {e.text};"], value(e)) if start is None else ([], start)
    if style == "steps":
        c, x = writer.make(1), writer.make(2)
        lines += [f"    if ({c.text}) {name} = {x.text};"]
        term = sv.If(sv.truth(c.term()), value(x), term)
        on = writer.small(1, 3)
        key, y = r.randrange(4), writer.make(2)
        lines += [f"    case ({on.text})", f"      3'd{key}: {name} = {y.text};", "      default: ;", "    endcase"]
        cw = max(3, on.w)
        term = sv.If(sv.is_case(sv.extend(on.term(cw, False), cw, False), sv.number(key, cw)), value(y), term)
    else:
        more, term = store_parts(r, writer, target, term)
        lines += more
    return Output(name, w, False, "  always_comb begin\n" + "\n".join(lines) + "\n  end", sv.simplify(term))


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
        how = r.choice(["typed", "untyped", "index", "packed", "memory", "generate", "part", "function", "function"])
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
        elif how == "function": o = constant_function(r, seed + 3 + k, f"g{k}", numbers, e, name, w)
        elif how == "part":
            v = r.choice(vectors)
            o = assigned(name, sv.select(v, numbers.sized(e), r.randint(1, v.w), r.choice(["+:", "-:"])), w)
        else:
            a, b = r.sample(vectors, 2)
            o = assigned(name, a.read(), w)
            other = assigned(name, b.read(), w)
            o.code = f"  if ({e.text}) begin\n  {o.code}\n  end else begin\n  {other.code}\n  end"
            o.term = sv.simplify(sv.If(sv.truth(e.term()), o.term, other.term))
        outputs.append(o)
    return inputs, outputs, []


def constant_function(r, seed, name, numbers, e, output, w):
    """A parameter whose value comes from a function with statements. The front end runs it."""
    formals, actuals = [], []
    for k, actual in enumerate((e, numbers.make(1))):
        v = sv.Variable(f"v{k}", r.choice([n for n in sv.EDGES if n <= 70]), r.random() < .5)
        kept = four_state_mode() and r.random() < .7   # otherwise the type is `bit`, which has no x and z
        v.term, v.in_function = sv.stored(actual, v.w), True
        if not kept and four_state_mode(): v.term, v.two_state = sv.two_state(v.term), True
        formals.append((v, "logic" if kept else "bit"))
        actuals.append(actual.text)
    def constant_writer(seed, more=()):
        writer = sv.Writer(seed, [*(v for v, _ in formals), *more], 130)
        writer.constant = True
        return writer
    writer = constant_writer(seed)
    # A variable of which only parts are stored. The rest is x, or 0 in a `bit`.
    part, kept = sv.Variable("part", r.choice(sv.EDGES), r.random() < .5), four_state_mode() and r.random() < .7
    part.in_function = True
    lines, part.term = store_parts(r, writer, part, sv.all_x(part.w) if kept else sv.number(0, part.w))
    if not kept and four_state_mode(): part.term, part.two_state = sv.two_state(part.term), True
    lines.insert(0, f"    {'logic' if kept else 'bit'} {'signed ' * part.signed}[{part.w - 1}:0] part;")
    if r.random() < .5: writer = constant_writer(seed + 1, [part])
    else: lines = []
    width = r.choice(sv.EDGES)
    start = sv.all_x(width) if four_state_mode() and r.random() < .4 else None
    inner = block(r, writer, name, width, writer.make(2), r.choice(["steps", "places"]), start)
    ports = ", ".join(f"input {kind} {'signed ' * v.signed}[{v.w - 1}:0] {v.name}" for v, kind in formals)
    body = inner.code.split("begin\n", 1)[1].rsplit("\n", 1)[0]
    o = assigned(output, sv.fixed(f"P{name}", inner.w, False, lambda: inner.term), w)
    o.code = (f"  function automatic logic [{inner.w - 1}:0] {name}({ports});\n{chr(10).join([*lines, body])}\n  endfunction\n"
              f"  localparam P{name} = {name}({', '.join(actuals)});\n{o.code}")
    return o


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
                if four_state_mode():   # each of these has rules of its own for x and z
                    made += [sv.binary("|", a, b)] + [sv.compare(op, a, b) for op in ("!=", "===", "!==", "==?", "!=?", ">", "<=")] + \
                            [sv.logical(op, a, b) for op in ("&&", "||", "->", "<->")] + [sv.inside(a, [b, (a, b)])]
                for e in made:
                    for w in (e.w, max(wa, wb) + 5, 130):
                        outputs.append((e, w))
    if four_state_mode():
        for a in by.values():
            made = [sv.unary(op, a) for op in ("+", "-", "~")] + [sv.reduction(op, a) for op in ("&", "~&", "|", "~|", "^", "~^")] + \
                   [sv.logical("!", a), sv.is_unknown(a), sv.repeat(3, a)] + [sv.counted(n, a) for n in ("$countones", "$onehot", "$onehot0", "$clog2")] + \
                   [sv.type_cast(n, w, s, a) for n, w, s in (("bit", 1, False), ("byte", 8, True), ("shortint", 16, True), ("int", 32, True),
                       ("longint", 64, True), ("logic", 1, False), ("integer", 32, True))] + \
                   [sv.size_cast(w, a) for w in widths] + [sv.sign_cast(s, a, t) for s in (False, True) for t in (False, True)]
            outputs += [(e, w) for e in made for w in (e.w, a.w + 5, 130)]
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
            if result == "wrong" and "found by" not in values:
                real, about = replay(inputs, o, wires, values, options.option)
                values["model"] = about
                if real is False:   # The model is right with these inputs, so the prover has a gap. Shared code of many outputs is harder to follow
                    if len(outputs) > 1:
                        attempt([o])
                        continue
                    result = "prover differs"
            rows.append((result, o.code.strip(), module(inputs, [o], wires) if result != "proved" else "", values))
    attempt(outputs)
    return job[:2], rows


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--table", action="store_true", help="every operator at pairs of widths, instead of random expressions")
    p.add_argument("--constants", action="store_true", help="expressions of constants, which the front end works out")
    p.add_argument("--four-state", action="store_true", help="values with x and z, in four-state models")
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
    global sv
    if o.four_state: import four_state as sv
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
