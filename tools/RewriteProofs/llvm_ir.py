"""Turns one C++ function, compiled to LLVM's textual intermediate code, into Z3 terms.

The function has one argument, the address of the model. run() follows every path and returns the memory of the model
afterwards. A shift by too many bits, a division by zero and memory nobody wrote give an unknown value, so a result that
depends on one can't be proven. Loops run for as many rounds as any input needs. Anything unknown raises Unsupported.
"""
import re
import time
import z3


class Unsupported(Exception):
    pass


NAME = r'%(?:"[^"]*"|[\w.$-]+)'
GLOBAL = r'@(?:"[^"]*"|[\w.$-]+)'
FLAGS = {"nuw", "nsw", "exact", "disjoint", "nneg", "samesign", "inbounds", "noundef", "nonnull", "tail", "musttail", "notail", "volatile",
         "zeroext", "signext", "inrange", "nusw", "noalias", "nocapture", "writeonly", "readonly", "immarg", "returned", "fastcc"}
ROUNDS = 600         # of a loop
SECONDS = 8          # for one function
WINDOW = 1088 // 8   # how far, in bytes, an index may reach from the constant part of an address


def split_top(text):
    """Splits at the commas outside brackets."""
    parts, level, start, quoted = [], 0, 0, False
    for i, c in enumerate(text):
        if c == '"': quoted = not quoted
        elif quoted: continue
        elif c in "([{<": level += 1
        elif c in ")]}>": level -= 1
        elif c == "," and level == 0:
            parts.append(text[start:i].strip())
            start = i + 1
    parts.append(text[start:].strip())
    return [p for p in parts if p]


def without_attributes(text):
    """The text without the flags and attributes at its start."""
    text = text.strip()
    while m := re.match(r"(align) \d+\s+|(dereferenceable|dereferenceable_or_null|range|captures|initializes|align)\([^()]*(?:\([^()]*\)[^()]*)*\)\s+|(\w+)\s+(?=\S)", text):
        if m[3] and m[3] not in FLAGS: break
        text = text[m.end():]
    return text


def take_type(text):
    """The type at the start of the text, and the rest. Flags and attributes before it are dropped."""
    text = without_attributes(text)
    if text[:1] in "[<{":
        level = 0
        for i, c in enumerate(text):
            level += (c in "[<{") - (c in "]>}")
            if level == 0: return text[:i + 1], text[i + 1:].strip()
    word = re.match(NAME + r"|[\w.]+", text)
    if not word: raise Unsupported(f"type in {text!r}")
    return word[0], text[word.end():].strip()


STRUCTS = {}   # the types of the fields of each structure, by its name


def fields_of(t):
    return split_top(STRUCTS[t].strip("<>{} ")) if t in STRUCTS else split_top(t.strip("<>{} "))


def size_of(t):
    """The size of a type in bytes. The compiler writes padding down as a field of its own."""
    if t in STRUCTS or t.startswith(("{", "<{")): return sum(size_of(f) for f in fields_of(t))
    if t == "ptr": return 8
    if m := re.fullmatch(r"i(\d+)", t): return 1 << max(0, ((int(m[1]) + 7) // 8 - 1).bit_length())
    if m := re.fullmatch(r"\[(\d+) x (.*)\]", t): return int(m[1]) * size_of(m[2])
    if m := re.fullmatch(r"<(\d+) x (.*)>", t): return int(m[1]) * size_of(m[2])
    raise Unsupported(f"size of {t}")


def lanes_of(t):
    m = re.fullmatch(r"<(\d+) x (.*)>", t)
    return (int(m[1]), m[2]) if m else None


def bits_of(t):
    if m := re.fullmatch(r"i(\d+)", t): return int(m[1])
    raise Unsupported(f"value of type {t}")


def same(a, b): return a is b or isinstance(a, z3.AstRef) and isinstance(b, z3.AstRef) and a.eq(b)


class Address:
    """An object, a constant offset and an offset that depends on inputs, both in bytes."""
    def __init__(self, base, at=0, moving=None):
        self.base, self.at, self.moving = base, at, moving


class Either:
    """One of two addresses in different objects or variables."""
    def __init__(self, condition, a, b):
        self.condition, self.a, self.b = condition, a, b

    def moved(self, by): return Either(self.condition, moved(self.a, by), moved(self.b, by))


def moved(address, by):
    return address.moved(by) if isinstance(address, Either) else Address(address.base, address.at + by, address.moving)


class Function:
    def __init__(self, text, name):
        self.unknowns = 0
        STRUCTS.clear()
        STRUCTS.update(re.findall(rf"^({NAME}) = type (<?\{{.*\}}>?)$", text, re.M))
        self.globals = {m[1]: m[2] for m in re.finditer(rf"^({GLOBAL}) = [^\n]*?\b(?:constant|global) ([^\n]*)$", text, re.M)}
        found = re.search(rf'^define [^\n]*@{name}\(([^\n]*?)\)[^\n]*\{{\n(.*?)^\}}', text, re.M | re.S)
        if not found: raise Unsupported(f"no function {name}")
        self.argument = re.findall(NAME, found[1])[0]
        self.blocks, label = {}, None
        for line in found[2].splitlines():
            line = re.sub(r"\s*;.*$", "", line) if '"' not in line else line
            if not line.strip(): continue
            if m := re.match(r'^("[^"]*"|[\w.$-]+):', line):
                label = "%" + m[1]
                self.blocks[label] = []
                continue
            if label is None:
                label = "%entry"
                self.blocks[label] = []
            code = self.blocks[label]
            line = re.sub(r"(, ![\w.]+ (![\w.]+|!\{[^}]*\}))+$", "", line.strip())
            if code and code[-1].startswith("switch") and "]" not in code[-1]: code[-1] += " " + line
            else: code.append(line)
        # The entry block has no label, and is named by a number after the arguments.
        self.entry = next(iter(self.blocks))

    def unknown(self, bits):
        self.unknowns += 1
        return z3.BitVec(f"unknown!{self.unknowns}", bits)

    # ---- values
    def value(self, t, text):
        text = text.strip()
        text = without_attributes(text)
        if text.startswith("%"):
            if text not in self.values or text in self.stale: raise Unsupported(f"unknown value {text}")
            return self.values[text]
        if lanes := lanes_of(t):
            n, item = lanes
            if text == "zeroinitializer": return [self.value(item, "0")] * n
            if text in ("poison", "undef"): return [self.value(item, text)] * n
            if m := re.fullmatch(r"splat \((.*)\)", text): return [self.value(*take_type(m[1]))] * n
            return [self.value(*take_type(part)) for part in split_top(text[1:-1])]
        if t.startswith("{") or t in STRUCTS:   # a small object in registers, as a list of its fields
            if text in ("zeroinitializer", "poison", "undef"):
                return [self.value(f, text if text != "zeroinitializer" or lanes_of(f) or f.startswith("{") else "null" if f == "ptr" else "0") for f in fields_of(t)]
            return [self.value(*take_type(part)) for part in split_top(text[1:-1])]
        if t == "ptr":
            if text.startswith("@"): return Address(text)
            if text == "null": return Address(None)
            if m := re.fullmatch(r"getelementptr\s*(?:inbounds|nuw|inrange\([^)]*\)|\s)*\((.*)\)", text): return self.step(m[1])
            raise Unsupported(f"address {text}")
        bits = bits_of(t)
        if text in ("true", "false"): return z3.BitVecVal(text == "true", 1)
        if text in ("poison", "undef"): return self.unknown(bits)
        if not re.fullmatch(r"-?\d+", text): raise Unsupported(f"constant {text}")
        return z3.BitVecVal(int(text), bits)

    def typed(self, text):
        return self.value(*take_type(text))

    def step(self, text):
        """getelementptr"""
        parts = split_top(text)
        return self.step_from(parts, self.typed(parts[1]))

    def step_from(self, parts, base):
        if isinstance(base, Either): return Either(base.condition, self.step_from(parts, base.a), self.step_from(parts, base.b))
        if not isinstance(base, Address): raise Unsupported("vector of addresses")
        t, out = parts[0], Address(base.base, base.at, base.moving)
        for k, part in enumerate(parts[2:]):
            if k:
                m = re.fullmatch(r"\[(\d+) x (.*)\]", t)
                if not m:
                    fields, k = fields_of(t), int(part.split()[-1])
                    out.at += sum(size_of(f) for f in fields[:k])
                    t = fields[k]
                    continue
                t = m[2]
            index = z3.simplify(self.typed(part))
            if index.size() < 64: index = z3.simplify(z3.SignExt(64 - index.size(), index))
            if z3.is_bv_value(index): out.at += index.as_signed_long() * size_of(t)
            else: out.moving = index * size_of(t) if out.moving is None else out.moving + index * size_of(t)
        return out

    # ---- memory: for each object, bytes by offset
    def bytes_at(self, memory, base, at, n):
        cells = memory.setdefault(base, {})
        if at in cells and cells[at][1] == n and cells[at][2] == 0: return cells[at][0]
        out = []
        for i in range(at, at + n):
            if i not in cells:
                if base is not None and str(base).startswith("@"): self.load_global(memory, base)
                if i not in cells: cells[i] = (self.unknown(8), 1, 0)
            term, size, part = self.cell(cells, i)
            out.append(term if size == 1 else z3.Extract(8 * part + 7, 8 * part, term))
        return z3.simplify(z3.Concat(*reversed(out))) if n > 1 else out[0]

    @staticmethod
    def cell(cells, i):
        return cells[i]

    @staticmethod
    def put(cells, at, term, n):
        for part in range(n): cells[at + part] = (term, n, part)
        # A stored value is one cell per byte; the first one also stands for the whole.

    def load_global(self, memory, name):
        text = self.globals.get(name)
        if text is None: raise Unsupported(f"global {name}")
        t, rest = take_type(text)
        cells = memory[name]
        def fill(t, rest, at):
            m = re.fullmatch(r"\[(\d+) x (.*)\]", t)
            if m:
                n, item = int(m[1]), m[2]
                if rest.startswith("zeroinitializer"):
                    for i in range(size_of(t)): self.put(cells, at + i, z3.BitVecVal(0, 8), 1)
                elif rest.startswith("["):
                    for i, part in enumerate(split_top(rest[1:rest.rindex("]")])): fill(*take_type(part), at + i * size_of(item))
                elif rest.startswith('c"'):
                    data = re.sub(rb"\\([0-9A-Fa-f]{2})", lambda m: bytes([int(m[1], 16)]), rest[2:rest.rindex('"')].encode("latin1"))
                    for i, b in enumerate(data): self.put(cells, at + i, z3.BitVecVal(b, 8), 1)
                else: raise Unsupported(f"global {name}")
            else:
                n = size_of(t)
                value = 0 if rest.startswith("zeroinitializer") else int(re.match(r"-?\d+", split_top(rest)[0])[0])
                self.put(cells, at, z3.BitVecVal(value, 8 * n), n)
        if t.startswith(("{", "%", "<{")):
            body = rest[rest.index("{") + 1:rest.rindex("}")]
            at = 0
            for part in split_top(body):
                pt, prest = take_type(part)
                fill(pt, prest, at)
                at += size_of(pt)
        else: fill(t, rest, 0)

    def places(self, memory, address, n):
        """The offsets that an address with a moving part can have, each with its condition."""
        total = z3.simplify(address.moving)
        near = range(address.at - WINDOW, address.at + WINDOW + 1, n)
        if address.base == "model":   # the variable it points into, or the next one if the compiler has moved the start back
            near = [at for start, end in self.fields if start - 16 <= address.at < end for at in range(start + (address.at - start) % n, end, n)]
        for at in near:
            cells = memory.get(address.base, {})
            if str(address.base).startswith("@") and not cells:
                memory[address.base] = cells
                self.load_global(memory, address.base)
            if all(at + i in cells for i in range(n)): yield at, total == z3.BitVecVal(at - address.at, 64)

    def load_bits(self, memory, address, n):
        if isinstance(address, Either): return z3.If(address.condition, self.load_bits(memory, address.a, n), self.load_bits(memory, address.b, n))
        if address.moving is None: return self.bytes_at(memory, address.base, address.at, n)
        out = self.unknown(8 * n)
        for at, here in self.places(memory, address, n): out = z3.If(here, self.bytes_at(memory, address.base, at, n), out)
        return out

    def store_bits(self, memory, address, value, n):
        if isinstance(address, Either):
            for c, a in ((address.condition, address.a), (z3.Not(address.condition), address.b)):
                self.store_bits(memory, a, z3.If(c, value, self.load_bits(memory, a, n)), n)
            return
        cells = memory.setdefault(address.base, {})
        if address.moving is None: return self.put(cells, address.at, value, n)
        places = list(self.places(memory, address, n))
        self.stray.append(z3.And(self.here, z3.Not(z3.Or([here for _, here in places]))))
        for at, here in places:
            self.put(cells, at, z3.If(here, value, self.bytes_at(memory, address.base, at, n)), n)

    def load(self, memory, t, address):
        if lanes := lanes_of(t):
            n = size_of(lanes[1])
            return [self.load(memory, lanes[1], moved(address, i * n)) for i in range(lanes[0])]
        if t == "ptr":
            if isinstance(address, Either): raise Unsupported("address in one of two objects")
            found = memory.get(address.base, {}).get(address.at)
            if address.moving is None and found and isinstance(found[0], Address): return found[0]
            return Address(self.unknown(64))
        value, bits = self.load_bits(memory, address, size_of(t)), bits_of(t)
        return value if value.size() == bits else z3.Extract(bits - 1, 0, value)

    def store(self, memory, t, value, address):
        if lanes := lanes_of(t):
            n = size_of(lanes[1])
            for i, v in enumerate(value): self.store(memory, lanes[1], v, moved(address, i * n))
            return
        if t == "ptr":
            if isinstance(address, Either) or address.moving is not None: raise Unsupported("address stored at a moving place")
            memory.setdefault(address.base, {})[address.at] = (value, 8, 0)
            return
        n = size_of(t)
        self.store_bits(memory, address, value if value.size() == 8 * n else z3.ZeroExt(8 * n - value.size(), value), n)

    # ---- control flow
    def targets(self, label):
        return re.findall(rf"label ({NAME})", self.blocks[label][-1])

    def loops(self, labels, entry):
        """The blocks in an order in which each follows all that lead to it. A loop is one item: its first block and its blocks."""
        number, low, stack, on, out = {}, {}, [], set(), []
        def visit(label):   # Tarjan's strongly connected components
            work = [(label, iter(self.targets(label)))]
            number[label] = low[label] = len(number)
            stack.append(label); on.add(label)
            while work:
                at, targets = work[-1]
                for t in targets:
                    if t not in labels: continue
                    if t not in number:
                        number[t] = low[t] = len(number)
                        stack.append(t); on.add(t)
                        work.append((t, iter(self.targets(t))))
                        break
                    if t in on: low[at] = min(low[at], number[t])
                else:
                    work.pop()
                    if work: low[work[-1][0]] = min(low[work[-1][0]], low[at])
                    if low[at] == number[at]:
                        part = []
                        while not part or part[-1] != at:
                            part.append(stack.pop())
                            on.discard(part[-1])
                        out.append(part)
        visit(entry)
        return [(p[0], None) if len(p) == 1 and p[0] not in self.targets(p[0]) else (None, set(p)) for p in out[::-1]]

    def find_joins(self):
        """For each block where paths meet again: the block at which they parted. Both run under the same condition."""
        def dominators(start, next_of):
            order, seen, stack = [], {start}, [(start, iter(next_of(start)))]
            while stack:
                label, targets = stack[-1]
                for t in targets:
                    if t not in seen:
                        seen.add(t)
                        stack.append((t, iter(next_of(t))))
                        break
                else: order.append(stack.pop()[0])
            order.reverse()
            place, before = {b: i for i, b in enumerate(order)}, {b: [] for b in order}
            for b in order:
                for t in next_of(b): before[t].append(b)
            above, changed = {start: start}, True
            while changed:
                changed = False
                for b in order[1:]:
                    new = None
                    for p in before[b]:
                        if p not in above: continue
                        if new is None: new = p
                        while new != p:
                            if place[new] > place[p]: new = above[new]
                            else: p = above[p]
                    if above.get(b) != new: above[b], changed = new, True
            return above
        def chain(above, b):
            while above[b] != b:
                b = above[b]
                yield b
        ways = {b: self.targets(b) for b in self.blocks}
        back = {b: [] for b in [*self.blocks, "end"]}
        for b, targets in ways.items():
            for t in targets or ["end"]: back[t].append(b)
        above, below = dominators(self.entry, lambda b: ways[b]), dominators("end", lambda b: back[b])
        loops, work = [], [(set(self.blocks), [self.entry])]
        while work:
            labels, starts = work.pop()
            for _, loop in self.sequence(labels, starts):
                if loop is None: continue
                loops.append(loop)
                head = next(b for b in loop if above[b] not in loop or b == self.entry)
                work.append((loop - {head}, [t for t in ways[head] if t in loop and t != head]))
        self.joins = {}
        for b in above:
            if len(back[b]) < 2 and not any(x in loop and b not in loop for loop in loops for x in back[b]): continue
            for d in chain(above, b):
                if any(d in loop and b not in loop for loop in loops): continue   # its condition is that of a single round
                if b in chain(below, d) and not any(b in loop and d not in loop for loop in loops): self.joins[b] = d
                break

    def run(self, memory, fields):
        """`memory` is the model: a dict from offset to (term, size in bytes, byte of the term). Returns it afterwards.
        `fields` has the start and end of each variable. Afterwards `stray` holds the conditions under which a store goes elsewhere."""
        self.fields, self.stray = fields, []
        self.values = {self.argument: Address("model")}
        self.phis = {label: [re.match(rf"({NAME}) = phi (.*)$", line).groups() for line in code if re.match(rf"{NAME} = phi ", line)] for label, code in self.blocks.items()}
        self.arrivals = {label: [] for label in self.blocks}   # (condition, memory, values of the phis)
        self.arrivals[self.entry] = [(z3.BoolVal(True), {"model": dict(memory)}, [])]
        self.final, self.stale, self.deadline = [], set(), time.time() + SECONDS
        self.find_joins()
        self.conditions = {}
        self.region(set(self.blocks), self.entry)
        if not self.final: raise Unsupported("the function never returns")
        return self.merge(self.final)[1]["model"]

    def region(self, labels, entry):
        for label, loop in self.loops(labels, entry):
            if loop is None: self.block(label)
            else: self.loop(loop)

    def loop(self, labels):
        heads = [label for label in labels if self.arrivals[label]]
        if not heads: return
        if len(heads) > 1: raise Unsupported("loop with two entries")
        head, inside, left = heads[0], labels - {heads[0]}, 0
        for round in range(ROUNDS):
            before = {t: len(self.arrivals[t]) for t in self.arrivals if t not in labels}
            ended = len(self.final)
            self.block(head)
            # Within a round, the way back to the first block is not followed.
            starts = [t for t in self.targets(head) if t in inside]
            for label, inner in self.sequence(inside, starts):
                if inner is None: self.block(label)
                else: self.loop(inner)
            left += any(len(self.arrivals[t]) > n for t, n in before.items()) or len(self.final) > ended
            if not self.arrivals[head]: break
            if round % 32 == 31:   # Is there an input that needs another one?
                solver = z3.Solver()
                solver.set("timeout", 2000)
                solver.add(z3.Or([c for c, _, _ in self.arrivals[head]]))
                if solver.check() == z3.unsat:
                    self.arrivals[head] = []
                    break
        else: raise Unsupported("a loop of too many rounds")
        if left > 1: self.stale |= self.defined(labels)   # several rounds end the loop, so these have no single value after it

    def sequence(self, labels, starts):
        """loops() for several first blocks."""
        done, out = set(), []
        for start in starts:
            if start in done: continue
            part = [(label, inner) for label, inner in self.loops(labels, start)]
            fresh = [(label, inner) for label, inner in part if (label or min(inner)) not in done]
            for label, inner in fresh: done |= inner or {label}
            out = fresh + out   # what the later start reaches first comes before what it shares
        return out

    def defined(self, labels):
        return {m[1] for label in labels for line in self.blocks[label] if (m := re.match(rf"({NAME}) = ", line))}

    def arrive(self, source, target, condition, memory):
        """Goes from a block to another. The values of the phis there are those of this moment."""
        if z3.is_false(condition): return
        values = []
        for _, code in self.phis[target]:
            t, text = take_type(code)
            by = {}
            for part in split_top(text):
                value, label = split_top(part.strip()[1:-1])
                by[label] = value
            values.append(self.value(t, by[source if source in by else self.entry_name(by)]))
        self.arrivals[target].append((condition, memory, values))

    def block(self, label):
        came, self.arrivals[label] = self.arrivals[label], []
        if not came: return
        if time.time() > self.deadline: raise Unsupported("takes too long")
        here, memory = self.merge(came)
        if label in self.joins: here = self.conditions[self.joins[label]]
        self.conditions[label] = self.here = here
        for k, (name, _) in enumerate(self.phis[label]):
            value = came[-1][2][k]
            for c, _, values in came[:-1]: value = self.choose(c, values[k], value)
            self.values[name] = value
        for line in self.blocks[label][len(self.phis[label]):]:
            if line.startswith("ret"): self.final.append((here, memory, []))
            elif line.startswith("unreachable"): pass
            elif line.startswith("br label"): self.arrive(label, self.targets(label)[0], here, memory)
            elif line.startswith("br"):
                c = z3.simplify(self.typed(split_top(line[3:])[0]) == 1)
                yes, no = self.targets(label)
                self.arrive(label, yes, z3.simplify(z3.And(here, c)), memory)
                self.arrive(label, no, z3.simplify(z3.And(here, z3.Not(c))), memory)
            elif line.startswith("switch"): self.switch(line, label, here, memory)
            else: self.instruction(line, memory)

    def switch(self, line, label, here, memory):
        m = re.match(rf"switch (.*?), label ({NAME}) \[(.*)\]", line)
        t, text = take_type(m[1])
        value, none, by_target = self.value(t, text), [], {}
        for number, target in re.findall(rf"i\d+ (-?\d+), label ({NAME})", m[3]):
            c = value == z3.BitVecVal(int(number), bits_of(t))
            none.append(z3.Not(c))
            by_target.setdefault(target, []).append(c)
        cases = [(target, z3.Or(cs)) for target, cs in by_target.items()]
        if m[2] in by_target: cases = [(t, z3.Or(c, z3.And(none)) if t == m[2] else c) for t, c in cases]
        else: cases.append((m[2], z3.And(none)))
        for target, c in cases: self.arrive(label, target, z3.simplify(z3.And(here, c)), memory)

    def merge(self, came):
        """The condition and the memory where several paths meet."""
        if len(came) == 1: return came[0][0], {b: dict(cells) for b, cells in came[0][1].items()}
        out = {}
        for base in {b for _, memory, _ in came for b in memory}:
            sides = [memory.get(base, {}) for _, memory, _ in came]
            cells = out[base] = {}
            if base != "model":   # a local variable that only some of the paths have written is unknown on the others, not on all
                sides = [dict(side) for side in sides]
                for side in sides:
                    for other in sides:
                        for at, (term, n, part) in list(other.items()):
                            if part == 0 and not isinstance(term, Address) and not any(at + i in side for i in range(n)): self.put(side, at, self.unknown(8 * n), n)
            for at in {at for side in sides for at in side}:
                found = [side.get(at) for side in sides]
                if any(f is None for f in found) or (isinstance(found[0][0], Address) and any(f != found[0] for f in found)): continue
                if all(f is found[0] or (f[1:] == found[0][1:] and same(f[0], found[0][0])) for f in found): cells[at] = found[0]
                elif all(f[1:] == found[0][1:] for f in found):
                    if found[0][2]: continue   # with the first byte
                    n = found[0][1]
                    whole = all(side.get(at + i) is not None and side[at + i][1:] == (n, i) and same(side[at + i][0], side[at][0]) for side in sides for i in range(n))
                    if not whole: raise Unsupported("paths that store values of different sizes")
                    term = found[-1][0]
                    for (c, _, _), f in zip(came[:-1], found[:-1]): term = z3.If(c, f[0], term)
                    self.put(cells, at, term, n)
                else:
                    parts = [f[0] if f[1] == 1 else z3.Extract(8 * f[2] + 7, 8 * f[2], f[0]) for f in found]
                    term = parts[-1]
                    for (c, _, _), p in zip(came[:-1], parts[:-1]): term = z3.If(c, p, term)
                    cells[at] = (term, 1, 0)
        return z3.simplify(z3.Or([c for c, _, _ in came])), out

    def choose(self, c, a, b):
        if same(a, b): return a
        if isinstance(a, list): return [self.choose(c, x, y) for x, y in zip(a, b)]
        if isinstance(a, Either) or isinstance(b, Either): return Either(c, a, b)
        if isinstance(a, Address):
            if (a.base is b.base or a.base == b.base) and a.at == b.at:   # else it may be two variables
                if a.moving is None and b.moving is None: return a
                return Address(a.base, a.at, z3.If(c, *(z3.BitVecVal(0, 64) if x.moving is None else x.moving for x in (a, b))))
            return Either(c, a, b)
        return z3.If(c, a, b)

    # ---- instructions
    def instruction(self, line, memory):
        m = re.match(rf"({NAME}) = (.*)$", line)
        out, code = (m[1], m[2]) if m else (None, line)
        word = code.split(None, 1)[0]
        while word in ("tail", "musttail", "notail"):
            code = code.split(None, 1)[1]
            word = code.split(None, 1)[0]
        rest = code[len(word):].strip()
        result = self.compute(word, rest, memory)
        if out:
            self.values[out] = result
            self.stale.discard(out)

    def compute(self, word, rest, memory):
        while (flag := re.match(r"(\w+)\s+", rest)) and flag[1] in FLAGS: rest = rest[flag.end():]
        if word in ("add", "sub", "mul", "and", "or", "xor", "shl", "lshr", "ashr", "udiv", "sdiv", "urem", "srem"):
            t, text = take_type(rest)
            a, b = (self.value(t, x) for x in split_top(text))
            return self.each(lambda x, y: self.arithmetic(word, x, y), a, b)
        if word == "icmp":
            test, rest = rest.split(None, 1)
            if test == "samesign": test, rest = rest.split(None, 1)
            t, text = take_type(rest)
            a, b = (self.value(t, x) for x in split_top(text))
            tests = {"eq": lambda x, y: x == y, "ne": lambda x, y: x != y, "ult": z3.ULT, "ule": z3.ULE, "ugt": z3.UGT, "uge": z3.UGE,
                     "slt": lambda x, y: x < y, "sle": lambda x, y: x <= y, "sgt": lambda x, y: x > y, "sge": lambda x, y: x >= y}
            if t == "ptr": raise Unsupported("comparison of addresses")
            return self.each(lambda x, y: z3.If(tests[test](x, y), z3.BitVecVal(1, 1), z3.BitVecVal(0, 1)), a, b)
        if word in ("zext", "sext", "trunc", "bitcast", "freeze"):
            if word == "freeze": return self.typed(rest)
            source, target = rest.rsplit(" to ", 1)
            t, text = take_type(source)
            return self.convert(word, self.value(t, text), t, target.strip())
        if word == "select":
            c, a, b = (self.typed(x) for x in split_top(rest))
            if isinstance(c, list): return [z3.If(k == 1, x, y) for k, x, y in zip(c, a, b)]
            return self.choose(c == 1, a, b)
        if word == "load":
            parts = split_top(rest)
            return self.load(memory, take_type(parts[0])[0], self.typed(parts[1]))
        if word == "store":
            parts = split_top(rest)
            t, text = take_type(parts[0])
            return self.store(memory, t, self.value(t, text), self.typed(parts[1]))
        if word == "getelementptr": return self.step(rest)
        if word == "alloca":
            self.unknowns += 1
            return Address(f"local{self.unknowns}")
        if word == "extractvalue":
            text, index = split_top(rest)
            return self.value("struct", take_type(text)[1])[int(index)]
        if word == "insertvalue":
            whole, part, index = split_top(rest)
            fields = list(self.typed(whole))
            fields[int(index)] = self.typed(part)
            return fields
        if word == "extractelement":
            v, i = (self.typed(x) for x in split_top(rest))
            i = z3.simplify(i)
            if z3.is_bv_value(i): return v[i.as_long()]
            out = self.unknown(v[0].size())
            for k, x in enumerate(v): out = z3.If(i == k, x, out)
            return out
        if word == "insertelement":
            v, x, i = (self.typed(p) for p in split_top(rest))
            i = z3.simplify(i)
            if not z3.is_bv_value(i): return [z3.If(i == k, x, y) for k, y in enumerate(v)]
            return [x if k == i.as_long() else y for k, y in enumerate(v)]
        if word == "shufflevector":
            parts = split_top(rest)
            both = self.typed(parts[0]) + self.typed(parts[1])
            t, text = take_type(parts[2])
            if text == "zeroinitializer": return [both[0]] * lanes_of(t)[0]
            picks = [p.split()[1] for p in split_top(text[1:-1])]
            return [self.unknown(both[0].size()) if p in ("poison", "undef") else both[int(p)] for p in picks]
        if word == "call": return self.call(rest, memory)
        raise Unsupported(word)

    def entry_name(self, by):
        """The name that phi uses for the entry block."""
        found = [label for label in by if label not in self.blocks]
        if len(found) != 1: raise Unsupported("phi without its block")
        return found[0]

    @staticmethod
    def each(f, *values):
        return [f(*row) for row in zip(*values)] if isinstance(values[0], list) else f(*values)

    def arithmetic(self, word, a, b):
        bits = a.size()
        if word == "add": return a + b
        if word == "sub": return a - b
        if word == "mul": return a * b
        if word == "and": return a & b
        if word == "or": return a | b
        if word == "xor": return a ^ b
        b = z3.simplify(b)
        if word in ("shl", "lshr", "ashr"):
            value = a << b if word == "shl" else z3.LShR(a, b) if word == "lshr" else a >> b
            return self.when(z3.ULT(b, bits), value)
        value = {"udiv": z3.UDiv, "sdiv": lambda x, y: x / y, "urem": z3.URem, "srem": z3.SRem}[word](a, b)
        good = b != 0
        if word[0] == "s": good = z3.And(good, z3.Or(a != 1 << (bits - 1), b != -1))
        return self.when(good, value)

    def when(self, good, value):
        good = z3.simplify(good)
        return value if z3.is_true(good) else z3.If(good, value, self.unknown(value.size()))

    def convert(self, word, value, source, target):
        a, b = lanes_of(source), lanes_of(target)
        if word == "bitcast":
            whole = z3.Concat(*reversed(value)) if isinstance(value, list) and len(value) > 1 else value[0] if isinstance(value, list) else value
            if not b: return whole
            n = whole.size() // b[0]
            return [z3.Extract(n * i + n - 1, n * i, whole) for i in range(b[0])]
        bits = bits_of(b[1] if b else target)
        def one(x):
            if word == "trunc": return z3.Extract(bits - 1, 0, x)
            return (z3.ZeroExt if word == "zext" else z3.SignExt)(bits - x.size(), x)
        return self.each(one, value)

    def call(self, rest, memory):
        m = re.match(rf"(.*?)({GLOBAL})\((.*)\)[^()]*$", rest)
        if not m: raise Unsupported(f"call {rest}")
        name, arguments = m[2], split_top(m[3])
        kind = re.match(r"@llvm\.((?:[a-z]+\.?)+?)(?=\.(?:p\d|i\d|v\d)|$)", name)
        if not kind: raise Unsupported(f"call of {name}")
        kind = kind[1].rstrip(".")
        if kind.startswith(("lifetime", "assume", "experimental.noalias", "dbg", "prefetch")): return None
        if kind in ("memcpy", "memmove", "memset"):
            size = z3.simplify(self.typed(arguments[2]))
            if not z3.is_bv_value(size): raise Unsupported("memory copy of a moving size")
            to, n = self.typed(arguments[0]), size.as_long()
            if kind == "memset":
                byte = self.typed(arguments[1])
                for i in range(n): self.store_bits(memory, moved(to, i), byte, 1)
                return None
            source, unit = self.typed(arguments[1]), 8 if n % 8 == 0 else 1
            values = [self.load_bits(memory, moved(source, i), unit) for i in range(0, n, unit)]
            for i, v in enumerate(values): self.store_bits(memory, moved(to, i * unit), v, unit)
            return None
        values = [self.typed(a) for a in arguments]
        if kind.startswith("vector.reduce."):
            out = values[0][0]
            for x in values[0][1:]: out = self.arithmetic(kind.rsplit(".", 1)[1], out, x)
            return out
        if kind.endswith(".with.overflow"):
            a, b = values
            signed, op = kind[0] == "s", kind[1:4]
            wide = z3.SignExt if signed else z3.ZeroExt
            n = a.size()
            total = {"add": lambda x, y: x + y, "sub": lambda x, y: x - y, "mul": lambda x, y: x * y}[op](wide(n, a), wide(n, b))
            low = z3.Extract(n - 1, 0, total)
            return [low, z3.If(total != wide(n, low), z3.BitVecVal(1, 1), z3.BitVecVal(0, 1))]
        if kind in ("ctlz", "cttz", "abs"): values = values[:1]
        if kind in ("fshl", "fshr"): return self.each(lambda a, b, s: self.funnel(kind, a, b, s), *values)
        return self.each(lambda *x: self.intrinsic(kind, *x), *values)

    @staticmethod
    def funnel(kind, a, b, s):
        n = a.size()
        both, by = z3.Concat(a, b), z3.ZeroExt(n, z3.URem(s, z3.BitVecVal(n, n)))
        return z3.Extract(2 * n - 1, n, both << by) if kind == "fshl" else z3.Extract(n - 1, 0, z3.LShR(both, by))

    def intrinsic(self, kind, a, b=None):
        n = a.size()
        bit = lambda i: z3.Extract(i, i, a)
        if kind == "ctpop": return z3.Sum([z3.ZeroExt(n - 1, bit(i)) for i in range(n)]) if n > 1 else a
        if kind in ("ctlz", "cttz"):
            out = z3.BitVecVal(n, n)
            for i in range(n) if kind == "ctlz" else reversed(range(n)): out = z3.If(bit(i) == 1, z3.BitVecVal(n - 1 - i if kind == "ctlz" else i, n), out)
            return out
        if kind == "bswap": return z3.Concat(*[z3.Extract(i + 7, i, a) for i in range(0, n, 8)])
        if kind == "bitreverse": return z3.Concat(*[bit(i) for i in range(n)]) if n > 1 else a
        if kind == "abs": return z3.If(a < 0, -a, a)
        if kind == "umin": return z3.If(z3.ULT(a, b), a, b)
        if kind == "umax": return z3.If(z3.ULT(a, b), b, a)
        if kind == "smin": return z3.If(a < b, a, b)
        if kind == "smax": return z3.If(a < b, b, a)
        if kind == "usub.sat": return z3.If(z3.ULT(a, b), z3.BitVecVal(0, n), a - b)
        if kind == "uadd.sat": return z3.If(z3.ULT(a + b, a), z3.BitVecVal(-1, n), a + b)
        raise Unsupported(f"llvm.{kind}")
