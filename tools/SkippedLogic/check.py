#!/usr/bin/env python3
"""Checks in a generated model (Vt.h) what formal/dafny/SkippedLogic.dfy assumes about it: that no logic is skipped although
something it reads has changed. See README.md. It reads the C++ as text, so it also covers paths that no test program takes.
"""
import argparse, collections, functools, re, sys
from pathlib import Path

NAME = r"(?:R0\.|this->)?\b([A-Za-z_]\w*)\b"
MARK = re.compile(r"(_own|_run\[(\d+)\]) \|= (?:_new(\d*) & )?0x([0-9a-f]+)ULL")
WHOLE = None   # every bit


class Function:
    def __init__(self, name, head): self.name, self.head, self.lines = name, head, []


class Cell:
    def __init__(self, bit, place):
        self.bit, self.place, self.body, self.wakes = bit, place, [], []   # wakes: (condition or None, bits)
        self.saved = {}   # the name of an old value: the text of the value

    @functools.cached_property
    def own(self):
        """Wires that only this cell uses. They aren't part of the model."""
        return set(re.findall(r"^    (?:u?int\d+_t|bool|vsim_rt::Wide<\d+>) (\w+)(?: = |\{)", "\n".join(self.body), re.M))

    @functools.cache
    def statements(self):
        """The statements at the top of the cell, each with its lines."""
        out, level = [], 0
        for line in self.body:
            if level == 0 and not line.startswith("    else"): out.append([])
            out[-1].append(line)
            level += line.count("{") - line.count("}")
        return out


def functions(text):
    """The member functions, by name. Overloads and versions share one entry."""
    found, now = {}, None
    for line in text:
        if now is None:
            m = re.match(r"  (?! )(?:template ?<[^>]*> )?[\w:<>,&* ]*?\b(\w+)\([^;]*\{$", line)
            if m: now = found.setdefault(m[1], Function(m[1], line))
        elif line == "  }": now = None
        else: now.lines.append(line)
    return found


def variables(text):
    """The variables of the model: members of the class and fields of its register blocks."""
    names = set()
    for line in text:
        if m := re.match(r"  (?:  )?(?!return |static )[\w:<>, ()\[\]*]+ ([as]\d+_\w+)(?:\{.*\}| = [^;()]*)?;(?: *//.*)?$", line): names.add(m[1])
    return names


def marks_of(line, own=None):
    """The cells that a line marks, as (word, bit)."""
    out = set()
    for m in MARK.finditer(line):
        word = own if m[1] == "_own" else int(m[2])
        out |= {(word, b) for b in range(64) if int(m[4], 16) >> b & 1}
    return out


def collected_marks(line):
    """The same for a line that collects marks for a word first: _new3 |= static_cast<uint64_t>(!(_o7 == R0.s7_x)) << 5;"""
    m = re.match(r"\s*(?:if constexpr \(_checked\) )?_new(\d+) \|= (.*);", line)
    if not m: return set()
    if bits := re.search(r"& 0x([0-9a-f]+)ULL$", m[2]): bits = int(bits[1], 16)
    else: bits = 1 << int((re.search(r"<< (\d+)$", m[2]) or [0, 0])[1])
    return {(int(m[1]), b) for b in range(64) if bits >> b & 1}


def closing(text, at):
    """The position after the bracket that closes the one at `at`."""
    level = 0
    for i in range(at, len(text)):
        level += (text[i] in "([{") - (text[i] in ")]}")
        if level == 0: return i + 1
    return len(text)


def sets_first(v, text):
    """Whether a block of the text sets v before it reads it, and nothing outside that block names v, as with the counter of a loop."""
    first = re.search(rf"\b{v}\b", text)
    if not first or not re.match(rf" = (?![^;]*\b{v}\b)", text[first.end():]): return False
    level = 0
    for m in re.finditer(rf"[{{}}]|\b{v}\b", text[first.start():]):
        level += (m[0] == "{") - (m[0] == "}")
        if level < 0: return not re.search(rf"\b{v}\b", text[first.start() + m.start():])
    return True


def split(text):
    """Splits at the commas outside brackets."""
    parts, level, start = [], 0, 0
    for i, c in enumerate(text):
        level += (c in "([{") - (c in ")]}")
        if c == "," and level == 0: parts.append(text[start:i]); start = i + 1
    return [*parts, text[start:]]


def constants(lines):
    """{name: value} of the _t123 of a cell that are constants, such as the position of the part that an instance drives."""
    known = {}
    for m in re.finditer(r"const (?:u?int\d+_t|auto) (_t\d+|_vw__t\d+) = (.*?);", "\n".join(lines)):
        text = re.sub(r"(static_cast<[^<>]*>|int64_t\{(\d+)\})", lambda c: c[2] or "", m[2])
        text = re.sub(r"\b(0x[0-9a-f]+|\d+)(?:ULL|LL|u)\b", r"\1", text)
        text = re.sub(r"_\w+", lambda n: str(known.get(n[0], n[0])), text)
        if c := re.fullmatch(r"(.*?) \? (.*) : (.*)", text): text = f"({c[2]}) if {c[1]} else ({c[3]})"
        if re.fullmatch(r"(?:0x[0-9a-f]+|\d+|if|else|[-+*&|^~<>=() ])+", text): known[m[1]] = eval(text) & (1 << 64) - 1
    return known


NUMBER = r"(?:static_cast<int64_t>\()?(?:int64_t\{)?(0x[0-9a-f]+|\d+)(?:ULL)?[)}]*"


def bits_read(text, start, end):
    """The bits of a variable that this use of it reads: (low, high), or WHOLE."""
    before, after = text[max(0, start - 60):start], text[end:end + 120]
    cast = r"(?:static_cast<uint(?:8|16|32|64)_t>\()*(?:R0\.)?$"
    if m := re.match(r"\)?\.(?:extract_u64)\(" + NUMBER + r", (\d+)\)", after): return int(m[1], 0), int(m[1], 0) + int(m[2])
    if m := re.match(r"\)?\.bit\(" + NUMBER, after): return int(m[1], 0), int(m[1], 0) + 1
    if re.search(r"vsim_bit\(" + cast, before) and (m := re.match(r"\)*, " + NUMBER + r"\)", after)): return int(m[1], 0), int(m[1], 0) + 1
    if (re.search(r"vsim_slice_shr\(" + cast, before) and (m := re.match(r"\)*, " + NUMBER + r" ?& 0x([0-9a-f]+)ULL", after))) or \
       (m := re.match(r"\)* >> (\d+)\) & (?:0x)?([0-9a-f]+)ULL", after)):
        low, mask = int(m[1], 0), int(m[2], 16)
        return low, low + mask.bit_length()
    if m := re.match(r"\)* & 0x([0-9a-f]+)ULL", after): return 0, int(m[1], 16).bit_length()
    return WHOLE


STORE = re.compile(r"\s*(?:\[[^=;]*\])?\s*(?:[-+|&^*]|<<|>>)?=(?!=)|(?:\[[^;]*?\])?\.(?:set_\w+|assign|fill|push\w*|insert|erase|clear|resize)\(|\+\+|--")


class Model:
    def __init__(self, path):
        text = Path(path).read_text(errors="replace")
        text = text[text.index("\nstruct Vt {"):].splitlines()   # after the runtime's own functions
        self.touches = dict(re.findall(r"(_clock_\d+)_touches = (\d+)", "\n".join(text)))   # VTouch: 1 is a clock, 2 anything
        self.functions, self.variables = functions(text), variables(text)
        self.uses = {}
        self.cells, self.order, self.repeats, self.causes = [], {}, [], collections.defaultdict(set)
        self.read_settle()
        self.read_marks()

    # ---- what a piece of code reads and writes
    def access(self, code, path=()):
        """({variable: set of bit ranges}, {variables written}) of some lines, with the functions they call."""
        reads, writes, text = collections.defaultdict(set), set(), "\n".join(code)
        hidden = set(re.findall(r"^\s+(?:const )?(?:u?int\d+_t|auto|bool|vsim_rt::Wide<\d+>|std::array<.*?>)&? (\w+)(?: =|\{|;)", text, re.M))
        for m in re.finditer(r"(?<![\w.])(R0\.|N0\.|_next0\.|_was\.)?([A-Za-z_]\w*)\b", text):
            name, end = m[2], m.end()
            if name in self.functions and text[end:end + 1] == "(" and name not in path and not m[1]:
                r, w = self.function_access(name, path)
                for v, ranges in r.items(): reads[v] |= ranges
                writes |= w
                writes |= self.changed_arguments(name, text[end + 1:closing(text, end) - 1])
            elif name in self.variables and (name not in hidden or m[1]):
                store = STORE.match(text, end)
                if m[1] in ("N0.", "_next0.") and not store: continue   # the next value, which counts once it is committed
                if store:
                    writes.add(name)
                    if text[store.start():store.end()].strip() not in ("=",) and "=" in store[0] and not store[0].strip().startswith(("=", "[")): reads[name].add(WHOLE)
                    continue
                if name in self.partial(text[text.rfind("\n", 0, end) + 1:text.find("\n", end) if "\n" in text[end:] else len(text)]): continue   # the bits that it keeps
                reads[name].add(bits_read(text, m.start(2), end))
        return reads, writes

    def changed_arguments(self, name, arguments):
        """The variables that a call passes by reference, so that the function may write them."""
        head = self.functions[name].head
        start = head.index("(", head.index(name))
        kinds = split(head[start + 1:closing(head, start) - 1])
        return {v for kind, given in zip(kinds, split(arguments)) if "&" in kind and "const" not in kind for v in re.findall(r"\w+", given) if v in self.variables}

    def function_access(self, name, path=()):
        if name not in self.uses: self.uses[name] = self.access(self.functions[name].lines, (*path, name))
        return self.uses[name]

    def parts_stored(self, cell, v):
        """The bits of v that a cell stores into, as a mask, or None if it may store into any of them. A store into some bits
        copies the others: v = (v & ~mask) | (value & mask)."""
        known, bits = constants(cell.body), 0
        for line in cell.body:
            for m in re.finditer(rf"\b{v}\b", line):
                if not STORE.match(line, m.end()): continue
                if w := re.match(r"\.set_u64\((\w+), (\d+),", line[m.end():]):
                    if (low := int(w[1]) if w[1].isdigit() else known.get(w[1])) is None: return None
                    bits |= (1 << int(w[2])) - 1 << low
                    continue
                mask = self.partial(line).get(v)
                if mask is None: return None
                if mask.startswith("~"): mask = known.get(mask[1:])
                elif w := re.search(r"& 0x([0-9a-f]+)ULL\)(?: << (\d+)\)*)?\)*;$", line): mask = int(w[1], 16) << int(w[2] or 0)
                else: mask = ~int(mask, 16)
                if mask is None: return None
                bits |= mask & (1 << 64) - 1
        return bits

    @staticmethod
    def partial(line):
        """{v: what it keeps} of a line that stores into some bits of v."""
        m = re.match(r"\s*(\w+) = static_cast<\w+>\(\(static_cast<uint64_t>\((\w+)\) & (~_t\d+|0x[0-9a-f]+)(?:ULL)?\) \| (.*)$", line)
        return {m[1]: m[3]} if m and m[1] == m[2] and not re.search(rf"\b{m[1]}\b", m[4]) else {}

    # ---- the settled logic
    def read_settle(self):
        for name, f in self.functions.items():
            if not (m := re.fullmatch(r"_settle_part(\d+)", name)): continue
            word, cell, k, level = int(m[1]), None, 0, 0
            for line in f.lines:
                if cell: level += line.count("{") - line.count("}")
                if not cell and (m := re.match(r"    if \(_own & 0x([0-9a-f]+)ULL\) \{$", line)):
                    cell, level = Cell((word, int(m[1], 16).bit_length() - 1), (word, k)), 1
                    k += 1
                    self.cells.append(cell)
                elif cell and level == 0: cell = None
                elif cell:
                    if m := re.match(r"    const auto (_was\w+) = (.*);$", line): cell.saved[m[1]] = m[2]
                    elif re.match(r"    (?:\{ const uint64_t _new|if \(.*\) \{ (?:_own|_run)| ?(?:_own|_run\[\d+\]) \|=)", line):
                        m = re.search(r"_new = -static_cast<uint64_t>\(\((.*)\) != 0\)|if \((.*)\) \{ (?:_own|_run)", line)
                        cell.wakes.append(((m[1] or m[2]) if m else None, marks_of(line, word)))
                    elif not re.match(r"    _own &= ~?0x", line): cell.body.append(line)
        body = "\n".join(self.functions["_settle_after"].lines)
        calls = [int(x) for x in re.findall(r"_settle_part(\d+)\(\)", body)]
        place = {w: i for i, w in enumerate(calls)}
        for m in re.finditer(r"for \(int _it = 0;.*?\n    \}", body, re.S): self.repeats.append({int(x) for x in re.findall(r"_settle_part(\d+)\(\)", m[0])})
        for c in self.cells: self.order[c.bit] = (place[c.place[0]], c.place[1])
        for m in re.finditer(r"_moved & 0x([0-9a-f]+)ULL\).*", body): self.causes[int(m[1], 16)] |= marks_of(m[0])

    def clocked_groups(self):
        """{bit: function} of the clocked processes that run only if something that they read changed since they last ran."""
        found, word = {}, None
        for f in self.functions.values():
            for line in f.lines:
                if m := re.search(r"_now = _run\[(\d+)\]", line): word = int(m[1])
                if m := re.search(r"if \((?:!_checks \|\| )?\(_now & 0x([0-9a-f]+)ULL\)\) (_clocked\d+)\(\)", line): found[word, int(m[1], 16).bit_length() - 1] = m[2]
        return found

    def read_marks(self):
        """Marks from outside the settled logic: for a variable, the cells that a comparison of it marks, and those of each function."""
        self.compared, self.by_function, self.sets = collections.defaultdict(set), collections.defaultdict(set), collections.defaultdict(int)
        for name, f in self.functions.items():
            if name.startswith("_settle"): continue
            text = "\n".join(f.lines)
            for line in f.lines:
                if marks := marks_of(line) or collected_marks(line):
                    if not re.search(r"\b(?:q_)?[as]\d+_", line): self.by_function[name] |= marks   # else only when those values changed
                    for v in re.findall(r"\w+", line):
                        self.compared[v[2:] if v.startswith("q_") else v] |= marks
            tested = re.sub(r"if \(!_checks\) \{[^{}]*\}", "", text)   # the other way to settle, by causes alone, isn't checked here
            for m in re.finditer(r"_changed \|= [^;]*;", tested):
                for x in re.findall(r"0x([0-9a-f]+)ULL", m[0]): self.sets[name] |= int(x, 16)
            if (r := re.search(r"_regs\[\] = \{(.*?)\};", text, re.S)) and (k := re.search(r"_marks\[\] = \{(.*?)\};", text, re.S)):
                marks = [(int(a), int(b, 16)) for a, b in re.findall(r"\{(\d+), 0x([0-9a-f]+)ULL\}", k[1])]
                rows = [(a, int(b)) for a, b in re.findall(r"offsetof\(NbaRegs0, (\w+)\), sizeof\([\w:]+\), (\d+),", r[1])]
                firsts = sorted({b for _, b in rows} | {len(marks)})
                for v, first in rows:
                    last = firsts[firsts.index(first) + 1]
                    self.compared[v] |= {(w, b) for w, bits in marks[first:last] for b in range(64) if bits >> b & 1}

        # What a process of its own changes counts when _settle() asks whether one ran.
        ran = [int(x, 16) for x in re.findall(r"_t\.\w+\(_ran\).*?_moved \|= 0x([0-9a-f]+)ULL", "\n".join(self.functions["_settle"].lines))]
        everything = "\n".join(line for f in self.functions.values() for line in f.lines)
        for m in re.finditer(r"_rp->touches = (\d+);\n(?:.*\n){1,3}?.*\b(_coro_\w+)\(std::move", everything): self.touches[m[2]] = m[1]
        for name in self.functions:
            kind = self.touches.get(name, "2" if name.startswith(("_coro_init_", "_coro_per_")) else "0")
            if ran and kind != "0": self.sets[name] |= ran[kind == "1"]
        # The mark can also come from a function that calls the one with the store.
        calls = {name: {x for x in re.findall(r"\b(\w+)(?:<\w+>)?\(", "\n".join(f.lines)) if x in self.functions} for name, f in self.functions.items()}
        self.callers = {}
        for name in self.functions:
            found, todo = {name}, [name]
            while todo:
                x = todo.pop()
                for g, called in calls.items():
                    if x in called and g not in found: found.add(g); todo.append(g)
            self.callers[name] = found

    # ---- the conditions of the proof
    def check(self):
        faults, facts = [], collections.Counter()
        access = {c.bit: self.access(c.body) for c in self.cells}
        readers, writers = collections.defaultdict(dict), collections.defaultdict(list)
        for c in self.cells:
            r, w = access[c.bit]
            for v, ranges in r.items(): readers[v][c.bit] = ranges
            for v in w: writers[v].append(c)
        clocked = self.clocked_groups()
        for d, name in clocked.items():
            text = "\n".join(self.functions[name].lines)
            for v, ranges in self.function_access(name)[0].items():
                if not sets_first(v, text): readers[v][d] = ranges
        same_loop = lambda a, b: any(a[0] in group and b[0] in group for group in self.repeats)
        for v, cells in writers.items():
            if len(cells) > 1:
                parts, taken = [self.parts_stored(c, v) for c in cells], 0
                for part in parts:
                    if part is None or part & taken: faults.append(("several writers", v, [c.bit for c in cells])); break
                    taken |= part
                else: facts["parts of one variable from several cells"] += 1
            for c in cells:
                part = self.parts_stored(c, v)
                for d, ranges in readers[v].items():
                    if d == c.bit: continue
                    if part is not None and WHOLE not in ranges and not any(part >> low & (1 << high - low) - 1 for low, high in ranges): continue   # other bits
                    facts["wire and reader"] += 1
                    if d not in clocked and self.order[d] < self.order[c.bit] and not same_loop(d, c.bit): faults.append(("reader before writer", v, c.bit, d))
                    if not self.wakes(c, v, d, ranges, access, set()): faults.append(("reader not marked", v, c.bit, d))
        outside = collections.defaultdict(set)   # variable: functions that write it
        for name in self.functions:
            if not name.startswith(("_settle", "init_")) and name != "Vt":   # everything runs after init_...()
                text = "\n".join(self.functions[name].lines)
                stores = set(re.findall(r"\bq_[as]\d+_\w+\.commit\w*\(([as]\d+_\w+)", text)) & self.variables   # q_a7_ram.commit(a7_ram)
                for v in self.access(self.functions[name].lines, tuple(self.functions))[1] | stores: outside[v].add(name)
        for v, cells in readers.items():
            if v in writers: continue
            for d in cells:
                facts["register or input and reader"] += 1
                if d in self.compared[v]: continue
                bad = [f for f in outside[v] if not any(d in self.by_function[g] or any(self.sets[g] & cause and d in woken for cause, woken in self.causes.items())
                                                        for g in self.callers[f])]
                if bad: faults.append(("change from outside not marked", v, d, sorted(bad)))
                elif not outside[v] and not any(d in woken for woken in self.causes.values()): facts["never written"] += 1
        return faults, facts

    def wakes(self, c, v, d, ranges, access, seen):
        """Whether cell c marks d when these bits of v change: always, by comparing v, or by comparing all that v follows from."""
        if v in seen: return True   # v follows from itself and from values that are compared
        covered = []
        for condition, marks in c.wakes:
            if d not in marks: continue
            if condition is None or "_chg0" in condition: return True
            for old, value in re.findall(r"!\((_was\w+) == (.*?)\)(?= \||$)", condition):
                if re.fullmatch(rf"(?:R0\.)?{v}", value): return True
                if re.search(rf"\b{v}\b", value):
                    m = re.search(rf"\b{v}\b", value)
                    part = bits_read(value, m.start(), m.end())
                    if re.match(rf"(?:R0\.)?{v}\[", value): part = "element"
                    covered.append(part)
        if covered:
            if "element" in covered: return True   # elements are not told apart here
            for r in ranges:
                if r is WHOLE or not all(any(lo <= b < hi for lo, hi in (x for x in covered if x)) for b in range(*r)): break
            else: return True
            if WHOLE in covered: return True
        # v may change only together with values that are compared. The statements that store it, whole ones at the top of the
        # cell, give the same v again if nothing else that they read has changed.
        makes = [lines for lines in c.statements() if any(STORE.match(line, m.end()) for line in lines for m in re.finditer(rf"\b{v}\b", line)) or
                 any(v in self.changed_arguments(m[1], line[m.end():closing(line, m.end() - 1) - 1]) for line in lines for m in re.finditer(r"\b(_shared\w*)\(", line) if m[1] in self.functions)]
        if not makes: return False
        needs = set(self.access([line for lines in makes for line in lines])[0]) | {x for lines in makes for line in lines for x in re.findall(r"\bs\d+_\w+", line) if x in c.own}
        made = access[c.bit][1] | c.own
        return all(self.wakes(c, r, d, {WHOLE}, access, seen | {v}) if r in made else self.changes_wake(r, d, access, seen | {v}) for r in needs - {v})

    def changes_wake(self, r, d, access, seen):
        """Whether every change of r, wherever it is made, marks d."""
        cells = [c for c in self.cells if r in access[c.bit][1]]
        return all(self.wakes(c, r, d, {WHOLE}, access, seen) for c in cells) if cells else d in self.compared[r]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("models", nargs="+", help="generated headers (Vt.h)")
    p.add_argument("--all", action="store_true", help="show every finding, not only the first 10 of each kind")
    o = p.parse_args()
    bad = 0
    for path in o.models:
        m = Model(path)
        faults, facts = m.check()
        kinds = collections.Counter(f[0] for f in faults)
        print(f"{path}: {len(m.cells)} cells and {len(m.clocked_groups())} clocked groups, " + ", ".join(f"{n} pairs of {k}" for k, n in facts.items()) + (": " + ", ".join(f"{n} {k}" for k, n in kinds.items()) if faults else ": all hold"))
        shown = collections.Counter()
        for f in faults:
            shown[f[0]] += 1
            if o.all or shown[f[0]] <= 10: print("  ", *f)
        bad += len(faults)
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
