#!/usr/bin/env python3
"""Checks in a generated model (Vt.h) what formal/dafny/SkippedLogic.dfy assumes about it: that no logic is skipped although
something it reads has changed. See README.md. It reads the C++ as text, so it also covers paths that no test program takes.
"""
import argparse, collections, functools, itertools, re, sys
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
        self.parts = None   # see Model.parts_stored

    @functools.cached_property
    def own(self):
        """Wires that only this cell uses. They aren't part of the model."""
        return set(re.findall(r"^    (?:u?int\d+_t|bool|vsim_rt::Wide<\d+>) (\w+)(?: = |\{)", "\n".join(self.body), re.M))

    @functools.cached_property
    def lines_with(self):
        """For each name the lines that use it."""
        found = collections.defaultdict(list)
        for line in self.body:
            for name in set(re.findall(r"\w+", line)): found[name].append(line)
        return found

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
    """Whether each use of v follows a store to v in the same block or one around it, as with the counter of a loop."""
    while first := re.search(rf"\b{v}\b", text):
        if not re.match(rf" = (?![^;]*\b{v}\b)", text[first.end():]): return False
        level, end = 0, len(text)
        for m in re.finditer(r"[{}]", text[first.start():]):
            level += 1 if m[0] == "{" else -1
            if level < 0: end = first.start() + m.start(); break
        text = text[end:]
    return True


def split(text):
    """Splits at the commas outside brackets."""
    parts, level, start = [], 0, 0
    for i, c in enumerate(text):
        level += (c in "([{") - (c in ")]}")
        if c == "," and level == 0: parts.append(text[start:i]); start = i + 1
    return [*parts, text[start:]]


def wrap(bits, signed): return lambda x: ((x & (1 << bits) - 1) ^ (1 << bits - 1)) - (1 << bits - 1) if signed else x & (1 << bits) - 1


CASTS = {f"{'' if signed else 'u'}int{bits}_t": wrap(bits, signed) for bits in (8, 16, 32, 64) for signed in (False, True)}
CASTS["vsim_sext"] = lambda x, bits: wrap(bits, True)(x)
LOOP = re.compile(r"\s*(?:VSIM_UNROLL )?for \(int32_t (_i\d+) = (-?\d+); \1 (<=|<|>=|>) (-?\d+); \1 ([-+])= (\d+)\)")


class Places:
    """The positions that a cell calculates from constants and from loops with fixed bounds, such as the part of a bus that an instance
    drives: const int64_t _t7 = (int64_t{_i3} * 4);"""
    def __init__(self): self.known, self.loops = {}, {}

    def read(self, line):
        """Takes in the constant or the loop that a line of the cell starts."""
        if m := LOOP.match(line):
            first, last, step = int(m[2]), int(m[4]), int(m[6]) * (1 if m[5] == "+" else -1)
            if m[3] in ("<=", ">="): last += 1 if step > 0 else -1
            self.loops[m[1]] = range(first, last, step)
        for m in re.finditer(r"const (u?int\d+_t|auto) (_[td]\d+|_vw__\w+) = (.*?);", line):
            text = self.python(m[3])
            self.known[m[2]] = text and (f"{m[1]}({text})" if m[1] != "auto" else text)

    def python(self, text):
        """A C++ expression as a Python one, or None if it needs more than constants."""
        text = re.sub(r"static_cast<(u?int\d+_t)>", r"\1", text)
        text = re.sub(r"int64_t\{([^{}]*)\}", r"int64_t(\1)", text)
        text = re.sub(r"\b(0x[0-9a-f]+|\d+)(?:ULL|LL|u)\b", r"\1", text)
        if c := re.fullmatch(r"([^?]*) \? ([^?]*) : ([^?]*)", text): text = f"({c[2]}) if {c[1]} else ({c[3]})"
        names = set(re.findall(r"(?<![\w.])[A-Za-z_]\w*", text)) - CASTS.keys() - {"if", "else"}
        return text if re.fullmatch(r"[\w\-+*&|^~<>=!() ,]+", text) and all(n in self.loops or self.known.get(n) for n in names) else None

    def names(self, text, found=()):
        """The loops that an expression follows from."""
        return {x for n in re.findall(r"_\w+", text) for x in ([n] if n in self.loops else self.names(self.known[n]) if self.known.get(n) else [])}

    def values(self, *texts):
        """The values that the expressions have together, once for each pass of the loops, or None."""
        texts = [self.python(t) for t in texts]
        if None in texts: return None
        loops = sorted({x for t in texts for x in self.names(t)})
        if (count := functools.reduce(int.__mul__, (len(self.loops[x]) for x in loops), 1)) > 1 << 14: return None
        out = []
        for passes in itertools.product(*(self.loops[x] for x in loops)):
            values = Values(self.known, CASTS | dict(zip(loops, passes)))
            out.append([eval(t, {"__builtins__": {}}, values) for t in texts])
        return out


class Values(dict):
    """Names with their values, worked out when they are needed."""
    def __init__(self, known, values): super().__init__(values); self.known = known
    def __missing__(self, name):
        if name not in self.known: raise KeyError(name)
        self[name] = eval(self.known[name], {"__builtins__": {}}, self)
        return self[name]


NUMBER = r"(?:static_cast<int64_t>\()?(?:int64_t\{)?(0x[0-9a-f]+|\d+)(?:ULL)?[)}]*"


def bits_read(text, start, end, element=None):
    """The bits of a variable that this use of it reads: (low, high), or WHOLE. The bits of an array follow each other, `element` each."""
    if element and (m := re.match(r"\[" + NUMBER + r"\]", text[end:end + 60])):
        at, inner = int(m[1], 0) * element, bits_read(text, start, end + m.end())
        return (at, at + element) if inner is WHOLE else (at + inner[0], at + inner[1])
    before, after = text[max(0, start - 60):start], text[end:end + 120]
    if after.startswith("["): return WHOLE
    cast = r"(?:static_cast<uint(?:8|16|32|64)_t>\()*(?:R0\.)?$"
    if m := re.match(r"\)?\.(?:extract_u64)\(" + NUMBER + r", (\d+)\)", after): return int(m[1], 0), int(m[1], 0) + int(m[2])
    if m := re.match(r"\)?\.extract<(\d+)>\(" + NUMBER, after): return int(m[2], 0), int(m[2], 0) + int(m[1])
    if m := re.match(r"\)?\.piece_u64<(\d+)>\(" + NUMBER + ", ", after): return int(m[2], 0), int(m[2], 0) + int(m[1])   # somewhere in there
    if m := re.match(r"\)?\.bit\(" + NUMBER, after): return int(m[1], 0), int(m[1], 0) + 1
    if re.search(r"vsim_bit\(" + cast, before) and (m := re.match(r"\)*, " + NUMBER + r"\)", after)): return int(m[1], 0), int(m[1], 0) + 1
    if (re.search(r"vsim_slice_shr\(" + cast, before) and (m := re.match(r"\)*, " + NUMBER + r" ?& 0x([0-9a-f]+)ULL", after))) or \
       (m := re.match(r"\)* >> (\d+)\) & (?:0x)?([0-9a-f]+)ULL", after)):
        low, mask = int(m[1], 0), int(m[2], 16)
        return low, low + mask.bit_length()
    if m := re.match(r"\)* & 0x([0-9a-f]+)ULL", after): return 0, int(m[1], 16).bit_length()
    return WHOLE


STORE = re.compile(r"\s*(?:\[[^=;]*\])?\s*(?:[-+|&^*]|<<|>>)?=(?!=)|(?:\[[^;]*?\])?\.(?:set_\w+|assign|fill|push\w*|insert|erase|clear|resize)\(|\+\+|--")


# The next value of a register follows a store into the present one.
KEEPS_UP = re.compile(r"\s*N0\.(\w+) = static_cast<[^;=]*>\(\(N0\.\1 & _pending\d+\) \| \(R0\.\1 & ~_pending\d+\)\);$")


class Model:
    def __init__(self, path):
        text = Path(path).read_text(errors="replace")
        text = text[text.index("\nstruct Vt {"):]   # after the runtime's own functions
        # Functions that C code can call. Everything runs after such a call.
        self.exported = {m[2] for m in re.finditer(r"_m->_changed = ~0ULL;\n(.*(?:\n  .*)*?)_m->(\w+)\((?=[^}]*\n  _m->_changed = ~0ULL;)", text)}
        named = collections.Counter(re.findall(r"\w+", text))
        text = text.splitlines()
        self.touches = dict(re.findall(r"(_clock_\d+)_touches = (\d+)", "\n".join(text)))   # VTouch: 1 is a clock, 2 anything
        self.functions, self.variables = functions(text), variables(text)
        self.dead = {name for name in self.functions if named[name] == 1}   # its text was copied to where it runs
        self.uses = {}
        kinds = r"(?:uint(8|16|32|64)_t|vsim_rt::Wide<(\d+)>)"
        self.elements = {m[3]: int(m[1] or m[2]) for line in text for m in re.finditer(rf"^ +std::array<{kinds}, \d+> ([as]\d+_\w+)(?=\{{|;)", line)}
        self.widths = {m[2]: int(m[1]) for line in text for m in re.finditer(r"^ +vsim_rt::Wide<(\d+)> ([as]\d+_\w+)(?=\{|;)", line)}
        self.cells, self.order, self.repeats, self.causes = [], {}, [], collections.defaultdict(set)
        self.read_settle()
        if self.skips: self.read_marks()

    # ---- what a piece of code reads and writes
    def access(self, code, path=()):
        """({variable: set of bit ranges}, {variables written}) of some lines, with the functions they call."""
        reads, writes, text = collections.defaultdict(set), set(), "\n".join(code)
        places, taken = Places(), 0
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
                if store and m[1] == "N0." and re.match(rf" = R0\.{name};", text[end:]): continue   # the next value starts out as the present one
                if m[1] in ("N0.", "_next0.") and not store: continue   # the next value, which counts once it is committed
                if store:
                    writes.add(name)
                    if text[store.start():store.end()].strip() not in ("=",) and "=" in store[0] and not store[0].strip().startswith(("=", "[")): reads[name].add(WHOLE)
                    continue
                if re.search(r" = static_cast<\w+>\(\(static_cast<uint64_t>\($", text[max(0, m.start() - 60):m.start()]):
                    line = text[text.rfind("\n", 0, end) + 1:text.find("\n", end) if "\n" in text[end:] else len(text)]
                    if name in self.partial(line): continue   # the bits that it keeps
                part = bits_read(text, m.start(2), end, self.elements.get(name))
                if part is WHOLE and (at := re.compile(r"\)?\.(?:extract_u64|extract<(\d+)>|bit)\(").match(text, end)):   # a place that moves with a loop
                    new = text.rfind("\n", 0, end) + 1
                    for line in text[taken:new].splitlines(): places.read(line)
                    taken, given = new, split(text[at.end():closing(text, at.end() - 1) - 1])
                    found = places.values(given[0], at[1] or (given[1] if len(given) > 1 else "1"))
                    if found and all(low >= 0 for low, _ in found): reads[name] |= {(low, low + n) for low, n in found}; continue
                reads[name].add(part)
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
        """The bits of v, or the elements of an array, that a cell stores into, as a mask, or None if it may store into any of them.
        A store into some bits copies the others: v = (v & ~mask) | (value & mask)."""
        if cell.parts is None:
            cell.parts, places, widths = {}, Places(), dict(self.widths)
            for line in cell.body:
                places.read(line)
                for m in re.finditer(r"vsim_rt::Wide<(\d+)> (\w+)(?=\{| =|;)", line): widths[m[2]] = int(m[1])
                for m in re.finditer(r"\b[as]\d+_\w+", line):
                    if STORE.match(line, m.end()):
                        new, old = self.part_stored(line, m[0], m.end(), places, widths), cell.parts.get(m[0], 0)
                        cell.parts[m[0]] = None if new is None or old is None else new | old
        return cell.parts.get(v)

    def part_stored(self, line, v, end, places, widths):
        """The same for one store."""
        after, first, element = line[end:], "0", self.elements.get(v)
        if after.startswith("["):
            if not element: return None
            at = closing(after, 0)
            first, after = f"({after[1:at - 1]})", after[at:]
        elif element: return None
        if m := re.match(r"\.set_(?:u64|wide)\(", after):
            given = split(after[m.end():closing(after, m.end() - 1) - 1])
            if m[0].startswith(".set_u64"): width = given[1].strip()
            elif given[1].strip() in widths: width = str(widths[given[1].strip()])
            elif w := re.fullmatch(r"\s*\(\(*(?:R0\.)?\w+\)*\.(?:extract|resize)<(\d+)>\([^()]*\)|\s*vsim_rt::Wide<(\d+)>::.*|\s*\(*vsim_rt::rep_wide<(\d+)>\([^()]*\)\)*", given[1]): width = w[1] or w[2] or w[3]
            else: return None
            at = places.values(first, given[0], width)
            return at and self.joined(element, ((k, (1 << n) - 1 << low if low >= 0 else (1 << n) - 1 >> -low) for k, low, n in at))
        mask = self.partial(line).get(v)
        if mask is None and not element: return None
        if element or mask.startswith("~"):
            at = places.values(first, (mask or "~-1")[1:] if (mask or "~").startswith("~") else str(~int(mask, 16)))
            return at and self.joined(element, at)
        if w := re.search(r"& 0x([0-9a-f]+)ULL\)(?: << (\d+)\)*)?\)*;$", line): return int(w[1], 16) << int(w[2] or 0)
        return ~int(mask, 16) & (1 << 64) - 1

    @staticmethod
    def joined(element, parts):
        """The parts (element, bits) of an array as one number, or None if it gets too long."""
        if not element: return functools.reduce(int.__or__, (bits for _, bits in parts), 0)
        parts = [(k, bits & (1 << element) - 1) for k, bits in parts if k >= 0]
        return None if any(k * element > 1 << 20 for k, _ in parts) else functools.reduce(int.__or__, (bits << k * element for k, bits in parts), 0)

    @staticmethod
    def partial(line):
        """{v: what it keeps} of a line that stores into some bits of v, or of an element of v."""
        m = re.match(r"\s*((\w+)(?:\[_\w+\])?) = static_cast<\w+>\(\(static_cast<uint64_t>\((\w+(?:\[_\w+\])?)\) & (~_t\d+|0x[0-9a-f]+)(?:ULL)?\) \| (.*)$", line)
        return {m[2]: m[4]} if m and m[1] == m[3] else {}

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
                    elif not re.match(r"    _own &= ~?0x", line) and not KEEPS_UP.match(line): cell.body.append(line)
        self.skips = "_settle_after" in self.functions   # a small model runs all its logic every time
        if not self.skips: return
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

        self.read_clocked_causes()

        # What a process of its own changes counts when _settle() asks whether one ran.
        settle = "\n".join(self.functions["_settle"].lines)
        ran = [int(x, 16) for x in re.findall(r"_t\.\w+\(_ran\).*?_moved \|= 0x([0-9a-f]+)ULL", settle)]
        # A force that follows its expression says so in _live_moved, which _settle() reads before and after the logic.
        if (m := re.search(r"if \(_force_set \|\| _live_moved\) \{[^}]*_moved \|= 0x([0-9a-f]+)ULL", settle)) and f"_settle_after(0x{m[1]}ULL)" in settle:
            self.sets["_apply_live_forces"] |= int(m[1], 16)
        everything = "\n".join(line for f in self.functions.values() for line in f.lines)
        for m in re.finditer(r"_rp->touches = (\d+);\n(?:.*\n){1,3}?.*\b(_coro_\w+)\(std::move", everything): self.touches[m[2]] = m[1]
        for m in re.finditer(r"\{&_Self::(\w+), (\d+), \d+\}", everything): self.touches[m[1]] = m[2]   # many processes start from a table
        for name in self.functions:
            kind = self.touches.get(name, "2" if name.startswith(("_coro_init_", "_coro_per_", "_coro_fork_")) else "0")
            if ran and kind != "0": self.sets[name] |= ran[kind == "1"]
        # The mark can also come from the functions that call the one with the store.
        self.callers, pointers, callbacks = collections.defaultdict(set), collections.defaultdict(set), set()
        LATER = r"(?<![\w)\]])\[(?!&)[^\[\]]*\]\("   # a lambda that something else calls: [](void* m) { ... }
        for f in self.functions.values():
            for line in f.lines:
                if m := re.search(r"\.(_fn_\w+) = \+\[\].*?_t->(\w+)\(", line): pointers[m[1]].add(m[2])   # a method of an interface
                elif re.search(LATER, line): callbacks |= set(re.findall(r"\w+", line)) & self.functions.keys()
        for name, f in self.functions.items():
            text = "\n".join(line for line in f.lines if not re.search(LATER, line))
            for x in re.findall(r"\b(\w+)(?:<\w+>)?\(", text):
                if x in self.functions: self.callers[x].add(name)
            for x in re.findall(r"\.(_fn_\w+)\)\(", text):
                for g in pointers[x]: self.callers[g].add(name)
        # What only the constructor calls. It runs everything at its end.
        self.startup, new = set(), {name for name in self.functions if name == "Vt" or name.startswith("init_")}
        while new:
            self.startup |= new
            new = {name for name, f in self.functions.items() if name not in self.startup | callbacks | self.exported and "VCoro" not in f.head
                   and self.callers[name] and self.callers[name] <= self.startup}

    def read_clocked_causes(self):
        """A clock edge that runs a process also notes a cause, under the same condition, and the commit marks cells by that:
        if ((_rose0[0] & 0x2ULL)) { _due |= 0x1ULL; } and, elsewhere, if ((((_rose0[0] & 0x2ULL)) != 0)) { try { seq1(); } ..."""
        plain = lambda condition: re.sub(r"!= 0|[() ]", "", condition)
        lines, causes, sites = [line for f in self.functions.values() for line in f.lines], collections.defaultdict(int), collections.defaultdict(list)
        for line in lines:
            if m := re.match(r"\s*if \((.*)\) \{ ((?:_(?:due|changed) \|= 0x[0-9a-f]+ULL; )+)\}$", line):
                for x in re.findall(r"0x([0-9a-f]+)", m[2]): causes[plain(m[1])] |= int(x, 16)
            elif m := re.match(r"\s*_due \|= (\w+) \? 0x([0-9a-f]+)ULL : 0;$", line): causes[m[1]] |= int(m[2], 16)
            elif m := re.match(r"\s*\{ const uint64_t _new = -static_cast<uint64_t>\(\(_fired & 0x([0-9a-f]+)ULL\) != 0\);", line): self.causes[int(m[1], 16)] |= marks_of(line)
        level, inside = 0, []   # the blocks that a line is in: (level, causes)
        for line in lines:
            if m := re.match(r"\s*if \((.*?)\) \{(?: |$)", line): inside.append((level, causes.get(plain(m[1]), 0)))
            known = functools.reduce(int.__or__, (c for _, c in inside), 0)
            for g in re.findall(r"\b(\w+)\(\)", line):
                if g in self.functions: sites[g].append(known)
            level += line.count("{") - line.count("}")
            while inside and inside[-1][0] >= level: inside.pop()
        for g, found in sites.items(): self.sets[g] |= functools.reduce(int.__and__, found)

    def told(self, f, d, path=()):
        """Whether cell d is marked, or everything runs, once function f has run: f does it, or each function that calls f."""
        if f in self.startup or d in self.by_function[f] or self.sets[f] == (1 << 64) - 1 or any(self.sets[f] & cause and d in woken for cause, woken in self.causes.items()): return True
        callers = self.callers[f] - {f}
        # A coroutine goes on after a wait, when only another coroutine that waits for it is still there.
        if "VCoro" in self.functions[f].head: callers = {g for g in callers if "VCoro" in self.functions[g].head}
        return bool(callers or f in self.exported) and all(self.told(g, d, (*path, f)) for g in callers if g not in path)

    def runs_all_after(self, f, v):
        """Whether f runs all logic after its last store to v."""
        text = "\n".join(self.functions[f].lines)
        stores = [m.end() for m in re.finditer(rf"\b{v}\b", text) if STORE.match(text, m.end())]
        return bool(stores) and (at := text.find("eval_comb0();", stores[-1])) >= 0 and "return" not in text[stores[-1]:at]

    # ---- the conditions of the proof
    def check(self):
        faults, facts = [], collections.Counter()
        # Forces that move because a cell stored what they follow count as a change from outside: _settle() runs the logic again.
        forces = ("_apply_live_forces",) if self.sets["_apply_live_forces"] else ()
        access = {c.bit: self.access(c.body, forces) for c in self.cells}
        readers, writers = collections.defaultdict(dict), collections.defaultdict(list)
        later = collections.defaultdict(list)   # cells that store into the next value of a register: a <= b in an always_comb
        for c in self.cells:
            r, w = access[c.bit]
            for v, ranges in r.items(): readers[v][c.bit] = ranges
            for v in w:
                stores = {m[1] for line in c.lines_with[v] for m in re.finditer(rf"(R0\.|N0\.)?\b{v}\b", line) if STORE.match(line, m.end())}
                (later if stores == {"N0."} else writers)[v].append(c)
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
            if name not in self.dead and not name.startswith(("_settle", "init_")) and name != "Vt":   # everything runs after init_...()
                text = "\n".join(self.functions[name].lines)
                stores = set(re.findall(r"\bq_[as]\d+_\w+\.commit\w*\(([as]\d+_\w+)", text)) & self.variables   # q_a7_ram.commit(a7_ram)
                for v in self.access(self.functions[name].lines, tuple(self.functions))[1] | stores: outside[v].add(name)
        for v, cells in readers.items():
            if v in writers: continue
            for d in cells:
                facts["register or input and reader"] += 1
                if d in self.compared[v]: continue
                bad = [f for f in outside[v] if not self.told(f, d) and not self.runs_all_after(f, v)]
                if later[v]: bad += [f"cell {c.bit}" for c in later[v]]   # only the commit, which compares, can wake d
                if bad: faults.append(("change from outside not marked", v, d, sorted(bad)))
                elif not outside[v] and not any(d in woken for woken in self.causes.values()): facts["never written"] += 1
        return faults, facts

    def wakes(self, c, v, d, ranges, access, seen):
        """Whether cell c marks d when these bits of v change: always, by comparing v, or by comparing all that v follows from."""
        # One value that isn't compared makes the whole answer no, so each has to be looked at only once.
        if v in seen: return True   # v follows from itself and from values that are compared
        seen.add(v)
        covered = []
        for condition, marks in c.wakes:
            if d not in marks: continue
            if condition is None or "_chg0" in condition: return True
            for old, value in re.findall(r"!\((_was\w+) == (.*?)\)(?= \||$)", condition):
                if re.fullmatch(rf"(?:R0\.)?{v}", value): return True
                if re.search(rf"\b{v}\b", value):
                    m = re.search(rf"\b{v}\b", value)
                    part = bits_read(value, m.start(), m.end(), self.elements.get(v))
                    covered.append(part)
        if WHOLE in covered: return True
        if covered:
            mask = lambda parts: functools.reduce(int.__or__, ((1 << high) - (1 << low) for low, high in parts), 0)
            stored, read = self.parts_stored(c, v), -1 if WHOLE in ranges else mask(ranges)
            if not (read if stored is None else read & stored) & ~mask(covered): return True   # all that c can change and d reads
        # v may change only together with values that are compared. The statements that store it, whole ones at the top of the
        # cell, give the same v again if nothing else that they read has changed.
        makes = [lines for lines in c.statements() if any(STORE.match(line, m.end()) for line in lines for m in re.finditer(rf"\b{v}\b", line)) or
                 any(v in self.changed_arguments(m[1], line[m.end():closing(line, m.end() - 1) - 1]) for line in lines for m in re.finditer(r"\b(_shared\w*)\(", line) if m[1] in self.functions)]
        if not makes: return False
        needs = set(self.access([line for lines in makes for line in lines])[0]) | {x for lines in makes for line in lines for x in re.findall(r"\bs\d+_\w+", line) if x in c.own}
        made = access[c.bit][1] | c.own
        return all(self.wakes(c, r, d, {WHOLE}, access, seen) if r in made else self.changes_wake(r, d, access, seen) for r in needs - {v})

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
        if not m.skips:
            print(f"{path}: runs all its logic every time, nothing to check")
            continue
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
