"""VeloSim two-state scenario for the pinned Verilator v5.050 Python driver."""
import difflib
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import time
import traceback

import velosim_builds
from velosim_differences import DIFFERENCES, ENDLESS, GOLDENS, MESSAGES, OUTPUTS, REFUSALS, TOPS, TRACES
from velosim_internals import APPLICATION_NAMES, BUILD_ONLY, INTERNALS, internal_check, vacuous
try:
    import velosim_vpi
except ImportError:  # A run directory without the module still runs every driver that needs no VPI.
    velosim_vpi = None
try:
    import velosim_sc
except ImportError:  # Likewise for SystemC.
    velosim_sc = None


def require_gate_dependencies():
    """Check the Z3 and jq probes used by the pinned gate before scheduling."""
    missing = []
    for program, option, pattern in (("z3", "--help", r"\busage\b"),
                                     ("jq", "--version", r"jq-[0-9]+\.[0-9]+")):
        try:
            output = subprocess.check_output([program, option], timeout=60, text=True,
                                             errors="replace", stderr=subprocess.DEVNULL)
        except (OSError, subprocess.SubprocessError):
            output = ""
        if not re.search(pattern, output, re.IGNORECASE):
            missing.append(program)
    if missing:
        raise SystemExit("VSIM_INFRA_DEPENDENCY " + ", ".join(missing)
                         + " unavailable in the full-gate process environment")


# Verilator options that tune, report on or debug Verilator itself. They cannot
# change what a correct model prints, so the C# path drops them and records the
# drop. A driver that inspects their output still fails its own check. Options
# with an effect on simulation results (such as --converge-limit) stay rejected.
TOOL_FLAGS = frozenset((
    "--debug", "--debug-collision", "--dump-tree", "--dump-tree-addrids", "--no-json-edit-nums",
    "--hierarchical", "-public", "--pins-inout-enables", "--trace-structs", "--trace-fst",
    "-fno-const-bit-op-tree", "-fno-dedup", "-fno-dfg-peephole", "-fno-dfg-push-down-sels",
    "-fno-inline-cfuncs", "-fno-life-post", "-fno-reloop", "-fno-subst", "-fno-subst-const",
    "-fno-table", "-fno-assemble", "--runtime-debug", "--no-decoration", "-no-l2name", "-no-dump-tree", "--build",
    "-bbox-unsup", "--bbox-unsup", "-no-MMD", "--no-MMD", "--no-unlimited-stack",
    "-structs-packed", "--structs-packed",
    "-fno-dfg", "--report-unoptflat",
    "+access+rwc",  # another simulator's debug visibility, given to every simulator but Verilator
))
TOOL_OPERANDS = {
    "--compiler": r"clang|gcc|msvc", "--debugi": r"[0-9]{1,2}", "--make": r"gmake", "-CFLAGS": r"-W[A-Za-z0-9=-]+|-ggdb",
    "-LDFLAGS": r"-ggdb|-rdynamic", "--expand-limit": r"[0-9]{1,10}",
    "--output-split": r"[0-9]{1,10}", "--output-split-cfuncs": r"[0-9]{1,10}",
    "--reloop-limit": r"[0-9]{1,10}", "-j": r"[0-9]{1,4}", "-MAKEFLAGS": r"-p", "--build-jobs": r"[0-9]{1,4}",
    "--fslice-element-limit": r"[0-9]{1,10}",
    "--output-split-ctrace": r"-1|[0-9]{1,10}",
    "--public": r"--private",  # the second one cancels the first
}
# Per-pass verbosity, such as --dumpi-tree 0 or --dumpi-V3LinkDot 6.
TOOL_LEVELS = re.compile(r"--(?:debugi|dumpi)-[A-Za-z0-9-]+")
# Reports that VeloSim writes itself. They hold only what VeloSim really counts,
# so a driver that looks for a figure of a Verilator pass still fails.
REPORT_OPTIONS = (["--stats"], ["--make", "json"])
# Configuration directives that only steer Verilator's optimizer or visibility.
VLT_DIRECTIVES = frozenset(("inline", "no_inline", "public", "clocker", "no_clocker",
                            "split_var"))
# Directives that vfe-cs applies. It rejects any other line in the file itself.
VLT_SOURCE_DIRECTIVES = frozenset(("full_case", "parallel_case", "timing_off", "timing_on"))


class VltAll(int):
    """The false value of test.vlt_all, which stays recognizable as fails=test.vlt_all."""


def config_contains_only(path, directives):
    """Accept a .vlt file only when it holds no directive outside the given set."""
    try:
        text = Path(path).read_text(encoding="utf-8")
    except (OSError, UnicodeError):
        return False
    lines = [line.strip() for line in re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.S).splitlines()]
    lines = [line for line in lines if line]
    return (lines[:1] == ["`verilator_config"]
            and all(line.split()[0] in directives for line in lines[1:]))


def tool_only_config(path):
    """Accept a .vlt file only when every directive in it is tool-only."""
    return config_contains_only(path, VLT_DIRECTIVES)


def source_config(path):
    """Accept a .vlt file whose directives are tool-only or apply to source lines."""
    return path.endswith(".vlt") and config_contains_only(path, VLT_DIRECTIVES | VLT_SOURCE_DIRECTIVES)


COVERAGE_KINDS = ("line", "toggle", "user", "expr", "fsm")
COVERAGE_DIRECTIVES = frozenset(("coverage_off", "coverage_block_off", "fsm_register_wrapper"))


def coverage_config(path):
    """Accept a .vlt file whose directives only choose what to cover."""
    return config_contains_only(path, COVERAGE_DIRECTIVES | VLT_DIRECTIVES)


def split_coverage_options(words):
    """Return the other options, the reader's coverage arguments, and whether instances are reported apart."""
    kept, chosen = [], []
    wanted = {}
    per_instance = False
    index = 0
    while index < len(words):
        word = words[index]
        index += 1
        name, equals, value = word.partition("=")
        name = re.sub(r"^--?(no-)?", lambda m: m.group(1) or "", name)
        on = not name.startswith("no-")
        name = name.removeprefix("no-")
        if name in ("coverage-expr-max", "coverage-max-width"):
            if not equals and index < len(words):
                value = words[index]
                index += 1
            chosen.extend(("--" + name, value))
        elif not word.startswith("-") and word.endswith(".vlt") and coverage_config(word) and not tool_only_config(word):
            chosen.extend(("--coverage-rules", word))
        elif not word.startswith("-") or equals:
            kept.append(word)
        elif word == "-Werror-COVERIGN":
            pass  # VeloSim does not warn about what it leaves uncovered.
        elif name == "coverage":
            wanted.update(dict.fromkeys(COVERAGE_KINDS, on))
        elif name.removeprefix("coverage-") in COVERAGE_KINDS and name.startswith("coverage-"):
            wanted[name.removeprefix("coverage-")] = on
        elif name in ("coverage-underscore", "trace-coverage"):
            wanted[name] = on
        elif name == "coverage-per-instance":
            per_instance = on
        else:
            kept.append(word)
    kinds = ["--coverage-" + kind for kind in COVERAGE_KINDS if wanted.get(kind)]
    if kinds:
        kinds += ["--" + name for name in ("coverage-underscore", "trace-coverage") if wanted.get(name)] + chosen
        if "-fno-inline" in words:
            kinds.append("--coverage-keep-modules")
    return kept, kinds, per_instance


def split_tool_options(groups):
    """Return the options that remain and the tool-only ones that were dropped."""
    words = [word for group in groups for word in shlex.split(group)]
    kept, dropped = [], []
    index = 0
    while index < len(words):
        word = words[index]
        index += 1
        if word in TOOL_FLAGS or (word.endswith(".vlt") and not word.startswith(("-", "+"))
                                  and tool_only_config(word)):
            dropped.append(word)
        elif (index < len(words)
              and (word in TOOL_OPERANDS and re.fullmatch(TOOL_OPERANDS[word], words[index])
                   or TOOL_LEVELS.fullmatch(word) and re.fullmatch(r"[0-9]{1,2}", words[index]))):
            dropped.extend((word, words[index]))
            index += 1
        else:
            kept.append(word)
    return kept, dropped


def split_report_options(groups):
    """Return the remaining options and the requested VeloSim reports."""
    words = [word for group in groups for word in shlex.split(group)]
    kept, reports = [], set()
    while words:
        found = next((option for option in REPORT_OPTIONS if words[:len(option)] == option), None)
        if found:
            reports.add(found[-1].lstrip("-"))
            del words[:len(found)]
        else:
            kept.append(words.pop(0))
    return kept, reports


def pinned_environment(text):
    """Return a numactl prefix that only places the run, or None for anything else."""
    words = shlex.split(text or "")
    if not words:
        return []
    placed = (words[0] == "numactl" and len(words) % 2 == 1
              and all(option in ("-m", "-C", "-N") and re.fullmatch(r"[0-9]+([,-][0-9]+)*", value)
                      for option, value in zip(words[1::2], words[2::2])))
    return words if placed else None


# Legal designs that Verilator stops with DIDNOTCONVERGE. Their only process is
# `always @* x = f(x);`, which waits for a change of x that nothing makes: a
# process cannot wake itself (IEEE 1800-2023 9.4.2). A correct model runs quietly.
SELF_WAKING = frozenset(("t/t_unopt_converge.v", "t/t_unopt_converge_initial.v"))

# Run goldens that record a stop caused by a bug in Verilator itself. The design
# checks its own result, so these drivers pass only if every check in it holds
# and it reaches its finish message. A stop as in the golden is a failure.
VERILATOR_BUG_GOLDENS = {
    "t_tri_struct_packed": "issue 4925: a value driven through an inout struct member is lost",
}


def golden_aborts(path):
    """Report whether an upstream golden ends in Verilator's fatal-stop banner."""
    try:
        return re.search(rb"^Aborting\.\.\.", Path(path).read_bytes(), re.M) is not None
    except (OSError, TypeError):
        return False


# These drivers compare against X outside Verilator, or divide by zero, and
# two-state mode cannot hold the result. They run with the reader's --four-state
# option, and their status says so.
FOUR_STATE = frozenset(("t_inside", "t_math_div", "t_math_signed5", "t_math_signed5_timing",
                        "t_select_runtime_range", "t_tri_assigndly_nba", "t_var_types"))

# The results of these drivers depend on when `disable iff` is read. They expect Verilator's choice, before the
# nonblocking updates of the clock tick, which is the reader's --early-disable-iff option. By default the reader
# follows IEEE 1800-2023 16.12 and reads it after them.
EARLY_DISABLE = frozenset(("t_assert_cover", "t_assert_cover_off", "t_sequence_intersect_varlen"))

# Front end errors that say a source is illegal, each with the wording Verilator
# uses for the same fault. Other front end errors mean "not supported" and can
# never satisfy a driver that expects its source to be refused.
ILLEGAL_SOURCE = {
    "VFE_STATIC_REF_ARGUMENT": r"argument passing by reference for subroutines with a lifetime of static",
    "VFE_CALL_PARENTHESES": r"Found definition of '[^']+' as a FUNC but expected a variable",
    "VFE_MODPORT_NAME": r"Can't find modport expression target|Modport item not found",
    "VFE_CONFIG_INSTANCE": r"Can't find top-level module for instance path",
    "VFE_INVALID_CALL_ARGUMENT": r"Too many arguments in call",
    "VFE_STREAM_WIDTH": r"Stream target requires|is narrower than the stream",
    "VFE_NO_TIMING": r"requires? --timing",
    "VFE_COVERGROUP_METHOD": r"syntax error, unexpected function",
    "VFE_FORCE_SELECT": r"must not have variable bit/part select|statement with complex select expression",
    "VFE_USER_FATAL": None,
    "VFE_USER_ERROR": None,
}


# Warnings that the front end gives with --lint, paired in the same way. Verilator
# stops at any warning, and so does --lint.
LINT_SOURCE = {
    "IMPLICITSTATIC": r"lifetime implicitly set to static",
    "UNOPTFLAT": r"Signal unoptimizable: Circular combinational logic",
    "STMTDLY": r"Ignoring (?:delay|timing control) on this \S+ due to --no-timing",
    "ASSIGNDLY": r"Ignoring (?:delay|timing control) on this \S+ due to --no-timing",
}


# Illegal code that Verilator reports only as something it does not support.
# IEEE 1800-2023 10.6.2 does not allow a variable select there.
ILLEGAL_ANYWAY = r"Unsupported: Force / release statement with complex select expression"


# Plain errors in which Verilator meets legal code that it does not handle.
VERILATOR_LIMIT = r"can't convert a CMETHODHARD '\w+' to constant|Expecting a data type, not DOT: "


def golden_refusals(path):
    """Return the faults a compile golden records, as {(file, line): [messages]}.

    Lines that Verilator refuses only because it lacks a feature are dropped with
    every follow-on error there. An empty result means that the source is legal.
    A message without a location is filed under None.
    """
    try:
        text = Path(path).read_text(encoding="utf-8", errors="replace")
    except (OSError, TypeError):
        return {}
    if not re.search(r"^%Error: Exiting due to", text, re.M) or "Internal Error" in text:
        return {}
    entries = []
    for line in text.splitlines():
        match = re.match(r"%(Error|Warning)(?:-(\w+))?: (?:([^\s:]+):(\d+):\d+: )?(.*)", line)
        if match and not match[5].startswith("Exiting due to"):
            entries.append((match[1], match[2], (match[3], int(match[4])) if match[3] else None, match[5]))
    # Warnings stop Verilator only when nothing worse was found.
    if any(kind == "Error" for kind, *_ in entries):
        entries = [entry for entry in entries if entry[0] == "Error"]
    limits = {where for _, code, where, message in entries
              if (code == "UNSUPPORTED" and not re.search(ILLEGAL_ANYWAY, message))
              or re.search(VERILATOR_LIMIT, message)}
    # A name whose declaration was dropped that way is also unknown where it is used.
    lost = {name for _, _, where, message in entries if where in limits
            for name in re.findall(r"Modport item not found: '(\w+)'", message)}
    faults = {}
    for _, _, where, message in entries:
        unknown = re.match(r"Can't find definition of '(\w+)' in dotted variable/method", message)
        if where not in limits and not (unknown and unknown[1] in lost):
            faults.setdefault(where, []).append(message)
    return faults


def golden_limit(path):
    """Report whether a compile golden stops only at a limit of Verilator itself."""
    try:
        text = Path(path).read_text(encoding="utf-8", errors="replace")
    except (OSError, TypeError):
        return False
    # An internal error ends the run at once, without the closing error count.
    if re.search(r"^%Error: Internal Error: ", text, re.M):
        return not re.search(r"^%Error(?!-UNSUPPORTED)(-\w+)?: (?!Internal Error: |Exiting due to)", text, re.M)
    if not re.search(r"^%Error: Exiting due to", text, re.M):
        return False
    # UNOPTFLAT says that Verilator would simulate the code slowly, not wrongly.
    codes = re.findall(r"^%(?:Error|Warning)(?:-(\w+))?: (?!Exiting due to)", text, re.M)
    if codes and all(code == "UNOPTFLAT" for code in codes):
        return True
    limit = "UNSUPPORTED" in codes or re.search(VERILATOR_LIMIT, text)
    return bool(limit) and not golden_refusals(path)


def refusal_mismatch(log, faults):
    """Explain why a front end log is not the refusal a driver expects, or return None.

    With golden faults, both sides must name the same source lines for the same
    reason. Without a golden, every error must at least say the source is illegal.
    """
    wording = {**ILLEGAL_SOURCE, **LINT_SOURCE}
    errors = []
    for line in log.splitlines():
        if "error:" not in line and not line.startswith("%Warning-"):
            continue
        # A $fatal is reported a second time in Verilator's form.
        if line.startswith("%Warning-USERFATAL: "):
            continue
        match = (re.match(r"elaboration error: (VFE_\w+) ([^\s:]+):(\d+) ", line)
                 or re.match(r"%Warning-(\w+): ([^\s:]+):(\d+): ", line))
        if not match or match[1] not in wording:
            return "unrelated error: " + line[:200]
        errors.append((match[1], (match[2], int(match[3]))))
    if not errors:
        return "source was accepted"
    if faults is None:
        return None
    # Verilator stops reading a file at a syntax error and reports nothing after it.
    stops = {key[0]: key[1] for key, messages in sorted(faults.items(), key=str)
             if key and any(m.startswith("syntax error") for m in messages)}
    explained = set()
    for code, where in errors:
        if where[1] > stops.get(where[0], where[1]):
            continue
        for key in (where, None):
            if wording[code] and any(re.search(wording[code], m) for m in faults.get(key, [])):
                explained.add(key)
                break
        else:
            return f"{code} at {where[0]}:{where[1]} is not in the golden"
    missing = [key for key in faults if key not in explained]
    return f"golden faults not reported: {missing}" if missing else None


def without_stops(source):
    """Let a design go on after a failed check. Its `stop macro follows a message already."""
    source = re.sub(r"(`define stop) \$stop\b", r"\1", source)
    return re.sub(r"\$stop\b", '$write("stopped at line %0d\\\\n", `__LINE__)', source)


def golden_difference(log, golden):
    """The lines that only one of the two files has, as "-golden" and "+log"."""
    texts = [Path(name).read_text(encoding="utf-8", errors="replace").splitlines() for name in (golden, log)]
    return tuple(line for line in difflib.unified_diff(*texts, n=0, lineterm="")
                 if not line.startswith(("---", "+++", "@@")))


def trace_changes(path):
    """Each signal's (time, value) changes in a VCD file, by its full name.

    A vector may leave out leading zeros (IEEE 1800-2023 21.7.2.1), and Verilator writes the index of a
    variable that it has split as (i) instead of [i]. Neither is a difference.
    """
    names, scope, changes, time_now = {}, [], {}, 0
    for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        words = line.split()
        if not words or words[0] in ("$end", "$dumpvars"):
            continue
        if words[0] == "$scope":
            scope.append(words[2])
        elif words[0] == "$upscope":
            scope.pop()
        elif words[0] == "$var":
            name = ".".join([*scope, *words[4:-1]])
            names.setdefault(words[3], []).append(re.sub(r"\((-?\d+)\)", r"[\1]", name))
        elif words[0][0] == "#":
            time_now = int(words[0][1:])
        elif words[0][0] != "$":
            value, code = words if len(words) == 2 else (words[0][0], words[0][1:])
            if value[0] == "b":
                value = "b" + (value[1:].lstrip("0") or "0")
            for name in names[code]:
                seen = changes.setdefault(name, [])
                if not seen or seen[-1][1] != value:
                    seen.append((time_now, value))
    return changes


def trace_difference(trace, golden):
    """What VeloSim records for each signal whose changes are not the golden's."""
    ours, theirs = trace_changes(trace), trace_changes(golden)
    return {name: tuple(ours.get(name, ())) for name in ours.keys() | theirs.keys()
            if ours.get(name) != theirs.get(name)}


def recorded_trace(name, trace, golden):
    """Whether the waveforms differ exactly as TRACES says. A long difference is recorded as a digest."""
    found, known = trace_difference(trace, golden), TRACES[name]
    if isinstance(known, str):
        found = hashlib.sha256(repr(sorted(found.items())).encode()).hexdigest()
    return found == known


def install(namespace):
    """Register a simulator in both the scheduler and its forkserver workers."""
    namespace["All_Scenarios"]["velosim"] = ["simulator", "simulator_st"]
    base = namespace["VlTest"]
    if velosim_sc and "VELOSIM_CSHARP_CLI" in os.environ:
        velosim_sc.announce()

    class Simulator(base):
        def _read(self):
            self.events = []
            self.refused = False
            self.standalone_rejection = None
            self.ignored_options = []
            self.verilator_internals = []
            self.not_applicable = False
            self.accepted = []
            self.differs = False
            self.tolerated = None  # Messages of a run whose difference is known, while it runs.
            self.compile_args = {}
            self.four_state = False
            self.limit_golden = None
            self.translated = None
            self.trace_format = "vcd-c"
            self.binary = None
            self.vpi_linked = False  # The driver's VPI application is part of the binary.
            self.phase = "driver"
            self.vlt_all = VltAll()
            try:
                super()._read()
            except Exception as exc:
                traceback.print_exc()
                self.errors = f"{type(exc).__name__}: {exc}"
                self._ok = False

        def _write_status(self):
            row = dict(id=self.name, driver_sha256=digest(self.py_filename),
                       seconds=round(time.time() - self._start_time, 3),
                       events=self.events, phase=self.phase, error=self.errors,
                       skip=self._skips, forced=self._force_pass,
                       driver_ok=bool(self.ok), qualified=False)
            if self.standalone_rejection is not None:
                row["standalone_rejection"] = self.standalone_rejection
            if self.ignored_options:
                row["ignored_options"] = self.ignored_options
            if self.verilator_internals:
                row["verilator_internals"] = self.verilator_internals
            if self.not_applicable:
                row["not_applicable"] = INTERNALS[self.name][0]
            if self.accepted:
                row["accepted_against_verilator"] = self.accepted
            if self.four_state:
                row["four_state"] = True
            if self.differs:
                row["intentional_difference"] = DIFFERENCES[self.name][0]
            if self.limit_golden:
                row["verilator_limit_golden_sha256"] = self.limit_golden
            Path(self.obj_dir, "velosim.json").write_text(json.dumps(row) + "\n")
            super()._write_status()

        def error(self, message):
            # Set aside a check of something only Verilator has. The rest of the
            # driver continues, so its design still has to run correctly.
            text = message.strip()
            if self.tolerated is not None and self.phase == "simulate":
                self.tolerated.append(text)
                return
            if self.phase == "driver" and internal_check(self.name, text):
                self.verilator_internals.append(text)
                return
            if self.phase == "driver" and any(re.fullmatch(pattern, text)
                                              for pattern in DIFFERENCES.get(self.name, ((), ()))[1]):
                self.accepted.append(text)
                return
            if (self.phase == "driver" and self.name in TRACES and text.startswith("VCD miscompares ")
                    and recorded_trace(self.name, self.trace_filename, self.golden_filename)):
                self.accepted.append(text)
                return
            tool = os.environ.get("WAVEDIFF", "wavediff")
            if message.startswith("VCD miscompares") and not shutil.which(shlex.split(tool)[0]):
                message = f"VSIM_TOOL: {tool} isn't installed, so the waveforms weren't compared: {message}"
            super().error(message)

        def error_keep_going(self, message):
            # A golden may differ in the recorded lines only.
            lines = GOLDENS.get(self.name)
            if lines and "VELOSIM_CSHARP_CLI" in os.environ and " miscompares; " in message:
                # A coverage driver compares the annotated source instead of the log.
                annotated = re.search(r" miscompares; (\S+/annotated/\S+) != (\S+)", message)
                found = golden_difference(*(annotated.groups() if annotated else (self.run_log_filename, self.golden_filename)))
                if found == lines:
                    self.accepted.append(message.strip())
                    return
                message = f"VSIM_ORACLE: not the recorded difference: {message}"
            super().error_keep_going(message)

        @staticmethod
        def managed(dotnet, path):
            """The path as the .NET host sees it."""
            path = str(Path(path).resolve())
            if dotnet.endswith(".exe"):
                return subprocess.check_output(["wslpath", "-w", path], text=True, timeout=30).strip()
            return path

        def known_refusal(self, status, log, product):
            """Whether the failed step refused illegal code with the recorded message and nothing else."""
            refusal = REFUSALS.get(self.name)
            if not refusal or self.velosim_status != status or product.exists():
                return False
            text = Path(log).read_text(encoding="utf-8", errors="replace")
            # The reader starts with a line that counts what it has read.
            if "\n".join(line for line in text.splitlines() if not line.startswith("classes=")).strip() != refusal:
                return False
            self.errors = None
            self.phase = "driver"
            self.events[-1]["known_difference"] = True
            self.accepted.append(refusal)
            self.refused = True
            return True

        def application_source(self, path):
            """A C++ source of the driver, with VeloSim's own name where the source has one that Verilator made up."""
            source, ours, theirs = APPLICATION_NAMES.get(self.name, (None, None, None))
            if path != source:
                return path
            text = Path(path).read_text(encoding="utf-8")
            if text.count(theirs) != 1:
                self.error("VSIM_ORACLE: the name to replace is not in " + path)
            copy = Path(self.obj_dir, Path(path).name)
            copy.write_text(text.replace(theirs, ours), encoding="utf-8")
            self.verilator_internals.append(f"{path} expects {theirs}")
            return str(copy)

        def run_past_stops(self, tolerated):
            """Accept a failed run only if its recorded difference is all that is wrong.

            The driver's design stops at its first failing check. A copy that
            goes on after each one has to print exactly what is recorded.
            """
            event = self.events[-1]
            if event["signal"] is not None or event["status"] in (124, 137):
                self.error(tolerated[0])
            source = os.fspath(self.compile_args.get("top_filename", self.top_filename))
            copy = Path(self.obj_dir, "past_stops", Path(source).name)
            copy.parent.mkdir(exist_ok=True)
            copy.write_text(without_stops(Path(source).read_text(encoding="utf-8")), encoding="utf-8")
            self.compile(**dict(self.compile_args, top_filename=os.fspath(copy)))
            log = os.fspath(copy.with_suffix(".log"))
            self.tolerated = []  # The recorded lines include the failed checks.
            try:
                self.step("simulate", 120, [self.binary], log, check_finished=False)
            finally:
                self.tolerated = None
            if self.events[-1]["status"] != 0:
                self.error("VSIM_ORACLE: the design does not finish after its known difference")
            printed = Path(log).read_text(encoding="utf-8", errors="replace").replace(os.fspath(copy), source)
            if tuple(printed.splitlines()) != OUTPUTS[self.name]:
                self.error("VSIM_ORACLE: not the recorded difference: " + tolerated[0])
            event["known_difference"] = True
            self.accepted.append(tolerated[0])

        def step(self, phase, seconds, args, log, **checks):
            # Let upstream own the PTY, exit checks and golden-file comparisons.
            self.phase = phase
            # Record wall-clock budgets separately from the model's simulated
            # time limit. Preserve the upstream checks and expected exit codes.
            event = dict(phase=phase, argv=args, log=log, checks=checks, timeout_seconds=seconds)
            self.events.append(event)
            self.velosim_status = None
            self.velosim_signal = None
            start = time.monotonic()
            try:
                self.run(cmd=[shlex.join(["timeout", "-k", "3", str(seconds), *args])],
                         logfile=log, **checks)
            finally:
                event.update(status=self.velosim_status, signal=self.velosim_signal,
                             seconds=round(time.monotonic() - start, 3))
            if self.velosim_signal is not None:
                self.error(f"Unexpected {phase} signal {self.velosim_signal}")
            if self.velosim_status not in ([1] if checks.get("fails") else [0]):
                self.error(f"Unexpected {phase} status {self.velosim_status}")
            # Some upstream checks always print an error but conditionally
            # compile out $stop outside Verilator. A later finish is insufficient.
            # Preserve explicit expected failures and matched golden contracts.
            if phase == "simulate" and not checks.get("fails") and not checks.get("expect_filename"):
                with open(log, "rb") as stream:
                    for line in stream:
                        if line.lstrip().startswith((b"%Error:", b"%Fatal:")):
                            event["unexpected_diagnostic"] = line[:512].decode("latin-1").strip()
                            self.error("VSIM_ORACLE: " + event["unexpected_diagnostic"])
            self.phase = "driver"

        def unsupported(self, reason):
            self.phase = "unsupported"
            self.error("VSIM-ADAPTER: " + reason)

        def compile(self, **kwargs):
            self.standalone_rejection = None
            if self.name in DIFFERENCES and kwargs.get("fails"):
                # Build the design instead of expecting Verilator's refusal.
                self.accepted.append(f"no refusal like {kwargs.get('expect_filename')}")
                self.compile(verilator_flags2=["--binary"])
                return
            self.compile_args = kwargs
            p = {**vars(self), **kwargs}
            p["v_flags2"] = velosim_builds.without_archives(self, p.get("v_flags2", []))
            if self.name in MESSAGES and "VELOSIM_CSHARP_CLI" in os.environ:
                p["expect_filename"] = None  # The front end's messages are compared below.
            self.binary = None
            self.vpi_linked = False
            self.refused = False
            # Only the dedicated scalar C# export accepts the complete keyed
            # pair. Refuse ambiguous channels before creating any outputs.
            csharp = "VELOSIM_CSHARP_CLI" in os.environ
            if csharp and velosim_sc and velosim_sc.wanted(p):
                velosim_sc.compile(self, p)
                return
            if csharp and velosim_vpi and velosim_vpi.wanted(p):
                velosim_vpi.compile(self, p)
                return
            projection = None
            for group in ("verilator_flags", "verilator_flags2", "verilator_flags3",
                          "driver_verilator_flags", "v_flags", "v_flags2", "v_other_filenames"):
                values = p.get(group, [])
                if csharp and group == "verilator_flags2":
                    pair = [word for value in values for word in shlex.split(value)]
                    if (len(pair) == 3 and pair[:2] == ["--protect-ids", "--protect-key"]
                            and pair[2].strip() and not pair[2].startswith(("-", "+"))):
                        projection = pair[2]
                        continue
                for value in values:
                    for token in shlex.split(value):
                        if token.partition("=")[0] in ("--protect-ids", "-protect-ids",
                                                       "--protect-key", "-protect-key",
                                                       "--protect-lib", "-protect-lib"):
                            self.unsupported("identifier protection requires backend support")
                            return
            coverage, per_instance = [], False
            model_name = None
            savable = False
            translate_only = False
            reports = set()
            if csharp and not projection:
                # A few drivers ask for a generated main program among the basic options.
                p["verilator_flags2"] = [*(word for word in velosim_vpi.words(p.get("verilator_flags"))
                                           if word in ("--exe", "--build", "--main")), *p.get("verilator_flags2", [])]
                words = velosim_vpi.words(p["verilator_flags2"])
                if "--main-top-name" in words[:-1]:
                    index = words.index("--main-top-name")
                    model_name = "" if words[index + 1] == "-" else words[index + 1]
                    del words[index:index + 2]
                if "--main" not in words and p["make_main"] and "--exe" in words:
                    # The program to link is the wrapper that the driver writes itself, named or not.
                    words = [word for word in words if word not in ("--exe", "../" + self.main_filename)]
                stage = {"--verilate", "--no-verilate"}.intersection(words)
                if stage:
                    # The driver asks for the translation and the C++ build in separate calls.
                    links = p.get("verilator_make_gmake", True)
                    words, _ = split_tool_options([shlex.quote(word) for word in words if word not in stage])
                    if len(stage) > 1 or set(words) - {"--cc"} or "--no-verilate" in stage and links and not self.translated:
                        self.unsupported("translation stage")
                        return
                    if "--no-verilate" in stage:
                        if links:
                            self.step("native", *self.translated)
                            self.binary = self.translated[1][-1]
                        return
                    translate_only = not links
                p["verilator_flags2"] = [shlex.quote(word) for word in words]
                for group in ("verilator_flags2", "v_flags2"):
                    words = [word for value in p.get(group, []) for word in shlex.split(value)]
                    kept, chosen, apart = split_coverage_options(words)
                    if len(kept) != len(words):
                        p[group] = [shlex.quote(word) for word in kept]
                    coverage += chosen
                    per_instance |= apart
                    kept = velosim_vpi.words(p.get(group))
                    if "--savable" in kept and p["make_main"]:
                        savable = True
                        p[group] = [shlex.quote(word) for word in kept if word != "--savable"]
                    kept, found = split_report_options(p.get(group, []))
                    if found:
                        p[group] = [shlex.quote(word) for word in kept]
                        reports |= found
                    if p["top_filename"] in SELF_WAKING:
                        # The limit counts repetitions that this design never needs.
                        kept = velosim_vpi.words(p.get(group))
                        if "--converge-limit" in kept[:-1]:
                            index = kept.index("--converge-limit")
                            p[group] = [shlex.quote(word) for word in kept[:index] + kept[index + 2:]]
                    kept, dropped = split_tool_options(p.get(group, []))
                    if dropped:
                        p[group] = [shlex.quote(word) for word in kept]
                        self.ignored_options.extend(dropped)
            # Drivers write fails=test.vlt_all, which is false in this scenario even
            # though the golden records a refusal. Legal code that only Verilator
            # refuses is built and run like any other; its golden does not apply.
            if csharp and not p.get("fails") and golden_limit(p.get("expect_filename")):
                self.limit_golden = digest(p["expect_filename"])
                p["expect_filename"] = None
            # For illegal code, take the expectation from the golden.
            faults = golden_refusals(p["expect_filename"]) if p.get("expect_filename") else None
            refusal = csharp and (bool(faults) or p.get("fails") is True and not p.get("expect_filename"))
            options = [] if projection else [opt for group in p.get("verilator_flags2", []) for opt in shlex.split(group)]
            # Both flag channels can request a generated main. Preserve all
            # other flags in their original channel, including file operands.
            if csharp:
                binary_flags = [arg for group in p["v_flags2"] for arg in shlex.split(group)
                                if arg == "--binary"]
                if options.count("--binary") + len(binary_flags) > 1:
                    self.unsupported("duplicate binary schedule")
                options.extend(binary_flags)
            # Parse supported standalone options cleanly (including multi-token
            # --top-module, --timescale, --timescale-override, --x-assign,
            # --x-initial, -D/-I/-y/-v/+libext+/+incdir+/+define+ and language ext flags)
            # without losing exact rejection records for unimplemented Verilator switches.
            range_preference = (csharp and len(options) == 2 and "--binary" in options
                                and "-Wno-ASCRANGE" in options)
            if range_preference:
                options.remove("-Wno-ASCRANGE")
            has_exe = False
            has_main = False
            has_trace = False
            no_timing_opt = False
            no_assert_case = False
            no_assert = False
            assert_case_opt = False
            no_stop_fail = False
            x_initial_edge = False
            autoflush_opt = False
            has_work_opt = False
            dpi_sources = []
            dpi_exts = (".c", ".cpp", ".cc", ".cxx")
            x_assign_mode = None
            x_initial_mode = None
            top_module = None
            timescale_override = None
            runtime_timeout = None
            extra_frontend_flags = []
            lang_ext_prefixes = (
                "+1800-2009ext+", "+1800-2012ext+", "+1800-2017ext+", "+1800-2023ext+",
                "+systemverilogext+", "+verilog2001ext+", "+1364-2005ext+",
            )
            valid_langs = {
                "1364-1995", "1364-2001-noconfig", "1364-2001", "1364-2005",
                "1800-2005", "1800-2009", "1800-2012", "1800-2017", "1800-2023", "VAMS-2.3",
            }
            rejected_opts = []
            def is_safe_wno(flag):
                if flag in ("-Wall", "--Wall", "-Wpedantic", "--Wpedantic"):
                    return True
                if flag in ("-Wno-fatal", "--Wno-fatal", "-Wno-CONSTRAINTIGN", "--Wno-CONSTRAINTIGN"):
                    return False
                return ((flag.startswith("-Wno-") and len(flag) > 5) or
                        (flag.startswith("--Wno-") and len(flag) > 6) or
                        (flag.startswith("-Wwarn-") and len(flag) > 7) or
                        (flag.startswith("--Wwarn-") and len(flag) > 8))
            safe_pass_flags = {
                "-O0", "-O1", "-O2", "-O3", "-fno-dfg", "-fno-expand", "--fno-expand",
                "-fno-case-table", "-fno-case-decoder", "-fgate", "--no-sched-zero-delay",
                "-fno-split", "--fno-split", "-fno-localize", "--fno-localize",
                "-fno-gate", "--fno-gate", "-fno-slice", "--fno-slice",
                "-fno-life", "--fno-life", "-fno-reorder", "--fno-reorder",
                "-fno-dead-assigns", "--fno-dead-assigns", "-fno-case", "-fno-case-tree",
                "-fno-combine", "--ftaskify-all-forked", "--no-skip-identical", "--no-fourstate",
            }
            safe_limit_flags = (
                "--unroll-stmts", "-unroll-count", "--unroll-count",
                "--comp-limit-blocks", "--func-recursion-depth",
            )
            simple_supported = {
                "--binary", "--cc", "--timing", "--no-timing", "--assert",
                "-fno-inline", "--fno-inline", "-fno-inline-funcs", "--fno-inline-funcs",
                "--public-flat-rw", "-Wno-CONSTRAINTIGN", "--no-assert-case",
                "--no-assert", "--assert-case", "--no-stop-fail", "--x-initial-edge",
            }
            trace_opts = {"--trace", "-trace", "--trace-vcd", "-trace-vcd"}
            if csharp:
                # --public makes every declaration readable and writable for C++ code, which is what this option does too.
                options = ["--public-flat-rw" if word == "--public" else word for word in options]
            model_main_ok = True
            oi = 0
            while oi < len(options):
                opt = options[oi]
                oi += 1
                base_opt, eq, eq_val = opt.partition("=")
                if opt == "--no-assert-case":
                    if csharp:
                        no_assert_case = True
                    else:
                        rejected_opts.append(opt)
                        model_main_ok = False
                elif opt in ("--no-assert", "--assert-case", "--no-stop-fail", "--x-initial-edge"):
                    if csharp:
                        if opt == "--no-assert":
                            no_assert = True
                        elif opt == "--assert-case":
                            assert_case_opt = True
                        elif opt == "--no-stop-fail":
                            no_stop_fail = True
                        else:
                            x_initial_edge = True
                    else:
                        rejected_opts.append(opt)
                        model_main_ok = False
                elif csharp and opt == "--autoflush":
                    autoflush_opt = True
                elif csharp and opt in ("-notrace", "--no-trace"):
                    has_trace = False
                elif csharp and (is_safe_wno(opt) or opt in safe_pass_flags):
                    continue
                elif csharp and base_opt in safe_limit_flags:
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if not re.fullmatch(r"[0-9]{1,10}", val) or int(val) > 2147483647:
                        rejected_opts.append(opt)
                        model_main_ok = False
                elif opt in simple_supported:
                    if opt == "--no-timing":
                        no_timing_opt = True
                elif opt in trace_opts:
                    has_trace = True
                elif opt == "--exe":
                    has_exe = True
                elif opt == "--main":
                    has_main = True
                elif base_opt in ("--timescale", "-timescale"):
                    if not eq:
                        if oi >= len(options):
                            rejected_opts.append(opt)
                        else:
                            oi += 1
                elif csharp and base_opt in ("--timescale-override", "-timescale-override"):
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if not val or val.startswith("-") or (timescale_override is not None and timescale_override != val):
                        rejected_opts.append(opt)
                    else:
                        timescale_override = val
                elif base_opt in ("--top-module", "--top"):
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if not val or val.startswith("-") or (top_module is not None and top_module != val):
                        rejected_opts.append(opt)
                    else:
                        top_module = val
                elif base_opt in ("--x-assign", "-x-assign"):
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if (not csharp and val != "0") or val not in ("0", "1", "fast", "unique") or (x_assign_mode is not None and x_assign_mode != val):
                        rejected_opts.append(opt)
                    else:
                        x_assign_mode = val
                elif csharp and base_opt in ("--x-initial", "-x-initial"):
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if val not in ("0", "fast", "unique") or (x_initial_mode is not None and x_initial_mode != val):
                        rejected_opts.append(opt)
                    else:
                        x_initial_mode = val
                elif csharp and opt == "--debug-runtime-timeout":
                    # Verilator's generated main stops the run after this many wall-clock seconds.
                    val = options[oi] if oi < len(options) else ""
                    oi += 1
                    if not re.fullmatch(r"[1-9][0-9]{0,4}", val):
                        rejected_opts.append(opt)
                    else:
                        runtime_timeout = val
                elif csharp and base_opt in ("--language", "-language"):
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if val not in valid_langs:
                        rejected_opts.append(opt)
                    else:
                        extra_frontend_flags.extend(["--language", val])
                elif csharp and (base_opt in ("-G", "--param") or (opt.startswith("-G") and len(opt) > 2)):
                    if opt.startswith("-G") and len(opt) > 2 and base_opt != "-G":
                        val = opt[2:]
                    elif eq:
                        val = eq_val
                    else:
                        val = options[oi] if oi < len(options) else ""
                        if oi < len(options):
                            oi += 1
                    if "=" not in val or val.startswith("="):
                        rejected_opts.append(opt)
                    else:
                        extra_frontend_flags.extend(["-G", val])
                elif csharp and base_opt in ("--work", "-work", "-libmap", "--libmap"):
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if not val or val.startswith("-"):
                        rejected_opts.append(opt)
                    else:
                        extra_frontend_flags.extend([base_opt, val])
                        if base_opt in ("--work", "-work"):
                            has_work_opt = True
                elif csharp and base_opt == "--replication-limit":
                    val = eq_val if eq else (options[oi] if oi < len(options) else "")
                    if not eq and oi < len(options):
                        oi += 1
                    if not re.fullmatch(r"[0-9]{1,10}", val) or int(val) > 2147483647:
                        rejected_opts.append(opt)
                    else:
                        extra_frontend_flags.extend(["--replication-limit", val])
                elif csharp and not opt.startswith(("-", "+")) and (
                        opt.endswith((".v", ".sv", ".vh", ".svh", ".vg")) or source_config(opt)):
                    extra_frontend_flags.append(opt)
                elif csharp and not opt.startswith(("-", "+")) and opt.endswith(dpi_exts):
                    dpi_sources.append(opt)
                elif csharp and opt in ("-D", "--D", "-U", "-I", "-y", "-v"):
                    if oi >= len(options) or options[oi].startswith(("-", "+")):
                        rejected_opts.append(opt)
                    else:
                        extra_frontend_flags.extend(["-D" if opt == "--D" else opt, options[oi]])
                        oi += 1
                elif csharp and opt.startswith("--D") and len(opt) > 3:
                    extra_frontend_flags.extend(["-D", opt[3:]])
                elif csharp and (opt.startswith(("+incdir+", "+define+", "+libext+", "-I", "-D", "-U", "-y", "-v", *lang_ext_prefixes))):
                    extra_frontend_flags.append(opt)
                else:
                    rejected_opts.append(opt)
                    model_main_ok = False
            if has_exe and not has_main:
                rejected_opts.append("--exe")
                model_main_ok = False
            # Upstream's CMake flow links the generated main without --exe.
            cmake = csharp and bool(p.get("verilator_make_cmake"))
            if has_main and not has_exe and not cmake:
                rejected_opts.append("--main")
                model_main_ok = False
            exe_main = has_main and (has_exe or cmake)
            # --binary or --exe --main without a harness requests a model-driven clock.
            # Never substitute this path for external mains, PLI, or unsupported flags.
            model_main = (("--binary" in options) or exe_main) and model_main_ok and not rejected_opts
            # The pinned lint entry point intentionally has no harness.
            # Recognize its complete positive contract. A custom compile
            # without a main must never be mistaken for a lint request.
            lint = csharp and p.get("verilator_flags") == [
                "--lint-only", "-Mdir", self.obj_dir, "--debug-check"]
            unlinked = csharp and p.get("verilator_make_gmake", True) is False
            header_dir = None
            words = []
            if unlinked:
                words = [word for group in p.get("verilator_flags", []) for word in shlex.split(group)]
                if "--dpi-hdr-only" in words and "-Mdir" in words[:-1]:
                    header_dir = Path(words[words.index("-Mdir") + 1])
            if (unlinked and not p["make_main"] and not p["make_top_shell"] and not options
                    and "--lint-only" not in words):
                lint = True  # Only the translation is asked for, and nothing can be linked.
            if lint:
                # A language version changes how the source is read, not what a lint run does.
                reads_only = (len(options) == 2 and options[0] in ("--language", "-language")
                              and options[1] in valid_langs)
                if (p["make_main"] or p["make_top_shell"] or p.get("verilator_make_gmake", True)
                        or not refusal and (options and not reads_only or p.get("expect_filename") or p.get("fails"))
                        or p.get("timing_loop") or p.get("verilator_flags3") or p.get("driver_verilator_flags")):
                    self.unsupported("unsupported positive lint contract")
            bad_make_flags = any(
                tok not in ("VM_PARALLEL_BUILDS=0", "VM_PARALLEL_BUILDS=1", "CPPFLAGS_ADD=-DVL_NO_LEGACY",
                            "CPPFLAGS_ADD=-DVL_DEBUG", "CPPFLAGS_ADD=-UVL_DEBUG")
                for group in (p.get("make_flags") or [])
                for tok in shlex.split(group)
            )
            if ((not lint and not model_main and not (p["make_main"] and p["make_top_shell"]))
                    or p["make_pli"] or bad_make_flags or (p.get("save_time") and not savable)):
                self.unsupported("custom host or PLI")
            timed = p.get("timing_loop", False)
            limit, scale = p["sim_time"], p["main_time_multiplier"]
            # Accept rounding noise from decimal unit ratios. Reserve room
            # for ten startup ticks and the final five-phase step.
            if (type(timed) is not bool or type(limit) is not int or limit <= 0
                    or type(scale) not in (int, float) or not 0 < scale < 2**64
                    or not math.isclose(round(scale), scale, rel_tol=1e-15)
                    or max(10, limit + 5) * round(scale) >= 2**64):
                self.unsupported("invalid host timing parameters")
            scale = round(scale)
            # Only route an explicit, golden-checked compile failure.
            # A successful elaboration, parser failure, timeout, or different
            # diagnostic must not satisfy a reduction limit contract.
            limit_check = (csharp and p.get("fails") is True and bool(p.get("expect_filename"))
                           and len(options) == 2 and options[0] == "--constraint-array-limit"
                           and re.fullmatch(r"[0-9]{1,10}", options[1]) is not None
                           and int(options[1]) <= 2147483647)
            if limit_check:
                refusal = False
            if p.get("fails") and not limit_check and not refusal:
                self.unsupported("expected compilation error requires diagnostic mapping")
            # Forward the pinned file list intact. Never consume a following
            # switch or the top filename as a missing library operand.
            flags = [arg for group in p["v_flags"] + p["v_flags2"] + p["v_other_filenames"]
                     for arg in shlex.split(group)]
            flag_exe = False
            flag_main = False
            remaining = iter(flags)
            for arg in remaining:
                base_arg, eq, eq_val = arg.partition("=")
                if arg in ("-f", "-v", "-y", "-I", "-D", "-U"):
                    operand = next(remaining, "")
                    if not operand or operand.startswith(("-", "+")) or (
                            arg == "-f" and operand != "input.vc"):
                        self.unsupported("compile argument " + arg + " " + operand)
                elif arg.startswith("-v") and len(arg) > 2:
                    continue
                elif csharp and arg == "--binary" and "--binary" in options:
                    continue
                elif arg in ("-fno-inline", "--fno-inline", "--cc", "--timing", "--no-timing", *trace_opts):
                    if arg in trace_opts:
                        has_trace = True
                    if arg == "--no-timing":
                        no_timing_opt = True
                    continue
                elif csharp and arg == "--no-assert-case":
                    no_assert_case = True
                    continue
                elif csharp and arg == "--no-assert":
                    no_assert = True
                    continue
                elif csharp and arg == "--assert-case":
                    assert_case_opt = True
                    continue
                elif csharp and arg == "--no-stop-fail":
                    no_stop_fail = True
                    continue
                elif csharp and arg == "--x-initial-edge":
                    x_initial_edge = True
                    continue
                elif csharp and arg == "--autoflush":
                    autoflush_opt = True
                    continue
                elif csharp and arg in ("-notrace", "--no-trace"):
                    has_trace = False
                    continue
                elif csharp and (is_safe_wno(arg) or arg in safe_pass_flags):
                    continue
                elif csharp and base_arg in safe_limit_flags:
                    val = eq_val if eq else next(remaining, "")
                    if not re.fullmatch(r"[0-9]{1,10}", val) or int(val) > 2147483647:
                        self.unsupported("compile argument " + arg + " " + val)
                    continue
                elif csharp and base_arg in ("--language", "-language"):
                    val = eq_val if eq else next(remaining, "")
                    if val not in valid_langs:
                        self.unsupported("compile argument " + arg + " " + val)
                    continue
                elif csharp and (base_arg in ("-G", "--param") or (arg.startswith("-G") and len(arg) > 2)):
                    if arg.startswith("-G") and len(arg) > 2 and base_arg != "-G":
                        val = arg[2:]
                    elif eq:
                        val = eq_val
                    else:
                        val = next(remaining, "")
                    if "=" not in val or val.startswith("="):
                        self.unsupported("compile argument " + arg + " " + val)
                    continue
                elif csharp and base_arg in ("--work", "-work", "-libmap", "--libmap"):
                    val = eq_val if eq else next(remaining, "")
                    if not val or val.startswith("-"):
                        self.unsupported("compile argument " + arg + " " + val)
                    if base_arg in ("--work", "-work"):
                        has_work_opt = True
                    continue
                elif csharp and base_arg == "--replication-limit":
                    val = eq_val if eq else next(remaining, "")
                    if not re.fullmatch(r"[0-9]{1,10}", val) or int(val) > 2147483647:
                        self.unsupported("compile argument " + arg + " " + val)
                    continue
                elif arg == "--exe":
                    flag_exe = True
                    continue
                elif arg == "--main":
                    flag_main = True
                    continue
                elif base_arg in ("--timescale", "-timescale"):
                    if not eq:
                        operand = next(remaining, "")
                        if not operand or operand.startswith("-"):
                            self.unsupported("compile argument " + arg + " " + operand)
                    continue
                elif csharp and base_arg in ("--timescale-override", "-timescale-override"):
                    val = eq_val if eq else next(remaining, "")
                    if not val or val.startswith("-") or (timescale_override is not None and timescale_override != val):
                        self.unsupported("compile argument " + arg + " " + val)
                    timescale_override = val
                    continue
                elif base_arg in ("--top-module", "--top"):
                    val = eq_val if eq else next(remaining, "")
                    if not val or val.startswith("-") or (top_module is not None and top_module != val):
                        self.unsupported("compile argument " + arg + " " + val)
                    top_module = val
                    continue
                elif base_arg in ("--x-assign", "-x-assign"):
                    val = eq_val if eq else next(remaining, "")
                    if (not csharp and val != "0") or val not in ("0", "1", "fast", "unique") or (x_assign_mode is not None and x_assign_mode != val):
                        self.unsupported("compile argument " + arg + " " + val)
                    x_assign_mode = val
                    continue
                elif csharp and base_arg in ("--x-initial", "-x-initial"):
                    val = eq_val if eq else next(remaining, "")
                    if val not in ("0", "fast", "unique") or (x_initial_mode is not None and x_initial_mode != val):
                        self.unsupported("compile argument " + arg + " " + val)
                    x_initial_mode = val
                    continue
                elif csharp and arg in ("-fno-inline-funcs", "--fno-inline-funcs"):
                    continue
                elif csharp and not arg.startswith(("-", "+")) and arg.endswith(dpi_exts):
                    if arg not in dpi_sources:
                        dpi_sources.append(arg)
                    continue
                elif csharp and arg == "--D":
                    operand = next(remaining, "")
                    if not operand or operand.startswith(("-", "+")):
                        self.unsupported("compile argument " + arg + " " + operand)
                    continue
                elif csharp and arg.startswith("--D") and len(arg) > 3:
                    continue
                elif csharp and not arg.startswith(("-", "+")) and source_config(arg):
                    continue
                elif not arg.startswith(("+incdir+", "+define+", "+libext+", "-I", "-D", "-U", "-y", *lang_ext_prefixes)) and not arg.endswith((".v", ".sv", ".vh", ".svh", ".vg")):
                    self.unsupported("compile argument " + arg)
            if flag_exe != flag_main:
                self.unsupported("unpaired --exe/--main")
            # A generated binary owns its deadlines. Unlike the Python
            # wrapper it never toggles an input just because it is named clk.
            if any(opt in ("-fno-inline", "--fno-inline") for opt in options):
                flags.append("-fno-inline")
            # This adapter supplies a C++ main and has no SystemC kernel.
            # Silently substituting that main can manufacture successes.
            if "--sc" in options or "-sc" in options:
                self.unsupported("SystemC host required")
            timescale = None
            all_ts = options + flags
            for index, option in enumerate(all_ts):
                if not csharp and option.partition("=")[0] in ("--timescale-override", "-timescale-override"):
                    self.unsupported("timescale override")
                if option.partition("=")[0] not in ("--timescale", "-timescale"):
                    continue
                _, equals, value = option.partition("=")
                if not equals:
                    value = all_ts[index + 1] if index + 1 < len(all_ts) else ""
                if not value or value.startswith("-"):
                    self.unsupported("missing timescale")
                if timescale is not None and timescale != value:
                    self.unsupported("duplicate timescale")
                # Leave unit and precision validation to the compiler CLI.
                timescale = value
            if timescale is not None and not csharp:
                flags.extend(["--timescale", timescale])
            self_driven = ("--binary" in options) or exe_main or (flag_exe and flag_main)
            if self_driven and timed:
                self.unsupported("conflicting binary and wrapper schedules")
            # A wrapper-driven model can suspend on input edges too.
            if "--no-timing" in options or no_timing_opt:
                if "--no-timing" not in flags:
                    flags.append("--no-timing")
                no_timing_opt = True
            elif self_driven or timed or "--timing" in options:
                flags.append("--timing")
            if not any("TEST_DUMPFILE=" in arg for arg in flags):
                flags.append("+define+TEST_DUMPFILE=" + self.trace_filename)
            # Check driver options before allocating the next build. Repeating
            # an invalid request must not collide with an abandoned directory.
            # CONSTRAINTIGN is Verilator-specific. Keep every unsupported
            # predicate fatal in C# and record this policy on the event.
            if csharp and not limit_check:
                if rejected_opts:
                    self.standalone_rejection = dict(reason="unsupported-options",
                                                     options=options, unsupported=rejected_opts,
                                                     flags=flags, expect_filename=p.get("expect_filename"))
                    self.unsupported("C# standalone driver contract")
                    return
            if csharp:
                # SV methods already use separate functions. Keep native
                # calls without requesting split process/class fragments.
                function_flags = ("-fno-inline-funcs", "--fno-inline-funcs")
                keep_calls = sum(flag in function_flags for flag in [*options, *flags])
                public_flat = options.count("--public-flat-rw")
                if (keep_calls > 1 or public_flat > 1 or
                        (public_flat and any(f in ("-fno-inline", "--fno-inline") for f in flags))):
                    self.unsupported("combined or repeated C# emission options")
                    return
            out = Path(self.obj_dir, f"build{len(self.events)}")
            out.mkdir()  # Refuse stale artifacts, including after a failed compile.
            runtime = []
            if "VELOSIM_CSHARP_CLI" in os.environ:
                # Forward pinned driver flags (-y, +libext+, +incdir+, -I,
                # +define+, -D, -U, -v, --top-module, language exts, and extra source files)
                # to vfe-cs while keeping honest unsupported rejection for unknown flags.
                dotnet = os.environ.get("VELOSIM_CSHARP_DOTNET", "dotnet")
                def managed(path):
                    path = str(Path(path).resolve())
                    if dotnet.endswith(".exe"):
                        return subprocess.check_output(["wslpath", "-w", path], text=True,
                                                       timeout=30).strip()
                    return path

                reason = None
                if flags[:2] != ["-f", "input.vc"]:
                    reason = "input-prefix"
                elif digest("input.vc") != "bb49c025a5101f458904e3a1408ed74f6d2a604ae7d6ecaf987e0d40a3cd9e00":
                    reason = "input-digest"
                elif p.get("expect_filename") and not limit_check and not refusal:
                    reason = "compile-golden"
                elif not self.name:
                    reason = "driver-name"
                if reason:
                    self.standalone_rejection = dict(reason=reason, options=options, unsupported=[],
                                                     flags=flags, expect_filename=p.get("expect_filename"))
                    self.unsupported("C# standalone driver contract")
                    return
                graph = out / "source.uhdm"
                args = [dotnet, managed(os.environ["VELOSIM_CSHARP_CLI"]),
                        "--no-skip-identical", "--uhdm", managed(graph), "-I", managed("t"),
                        "-y", managed("t"), "+libext+.v",
                        # Verilator documents shortreal as an alias of real, and its tests rely on it.
                        "--shortreal-as-real"]
                # Time literals become numbers in the front end, so it needs the scale as much as the reader does.
                if timescale is not None:
                    args.extend(["--timescale", timescale])
                if timescale_override is not None:
                    args.extend(["--timescale-override", timescale_override])
                if self.name in TOPS:
                    args.extend(["--top-module", TOPS[self.name]])
                if top_module is not None:
                    args.extend(["--top-module", top_module])
                if dpi_sources:
                    # The C half is compiled with -DVERILATOR. Both halves must take the same branch.
                    args.extend(["-D", "VERILATOR", "-D", "verilator"])
                if "--timing" in options:
                    # Verilator defines this for an explicit --timing. It says only that delays run, as they do here.
                    args.extend(["-D", "VERILATOR_TIMING"])
                no_inline = any(flag in ("-fno-inline", "--fno-inline") for flag in flags[2:])
                rest = [*extra_frontend_flags, *flags[2:]]
                idx = 0
                while idx < len(rest):
                    flag = rest[idx]
                    idx += 1
                    base_flag, feq, fval = flag.partition("=")
                    if flag in ("-fno-inline", "--fno-inline", *function_flags, "--cc", "--exe", "--main", "--no-assert-case", "--no-assert", "--assert-case", "--no-stop-fail", "--x-initial-edge", "--autoflush", "-notrace", "--no-trace", *trace_opts):
                        continue  # Handled at process emission and native compilation below.
                    if flag in ("--binary", "--timing", "--no-timing"):
                        continue  # Implemented by reader/host timing flags below.
                    if is_safe_wno(flag) or flag in safe_pass_flags:
                        continue
                    if base_flag in safe_limit_flags:
                        val = fval if feq else (rest[idx] if idx < len(rest) else "")
                        if not feq and idx < len(rest):
                            idx += 1
                        if not re.fullmatch(r"[0-9]{1,10}", val) or int(val) > 2147483647:
                            self.unsupported("C# standalone option " + flag)
                            return
                        continue
                    if base_flag in ("--timescale", "-timescale", "--timescale-override", "-timescale-override"):
                        if not feq and idx < len(rest):
                            idx += 1
                        continue
                    if base_flag in ("--top-module", "--top"):
                        if not feq and idx < len(rest):
                            idx += 1
                        continue
                    if base_flag in ("--x-assign", "-x-assign", "--x-initial", "-x-initial"):
                        if not feq and idx < len(rest):
                            idx += 1
                        continue
                    if base_flag in ("--language", "-language"):
                        val = fval if feq else (rest[idx] if idx < len(rest) else "")
                        if not feq and idx < len(rest):
                            idx += 1
                        if val not in valid_langs:
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["--language", val])
                        continue
                    if base_flag in ("-G", "--param") or (flag.startswith("-G") and len(flag) > 2):
                        if flag.startswith("-G") and len(flag) > 2 and base_flag != "-G":
                            val = flag[2:]
                        elif feq:
                            val = fval
                        else:
                            val = rest[idx] if idx < len(rest) else ""
                            if idx < len(rest):
                                idx += 1
                        if "=" not in val or val.startswith("="):
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["-G", val])
                        continue
                    if base_flag in ("--work", "-work", "-libmap", "--libmap"):
                        val = fval if feq else (rest[idx] if idx < len(rest) else "")
                        if not feq and idx < len(rest):
                            idx += 1
                        if not val or val.startswith("-"):
                            self.unsupported("C# standalone option " + flag)
                            return
                        if base_flag in ("-libmap", "--libmap"):
                            args.extend([base_flag, managed(val) if os.path.isabs(val) else val])
                        else:
                            args.extend([base_flag, val])
                        continue
                    if base_flag == "--replication-limit":
                        val = fval if feq else (rest[idx] if idx < len(rest) else "")
                        if not feq and idx < len(rest):
                            idx += 1
                        if not re.fullmatch(r"[0-9]{1,10}", val) or int(val) > 2147483647:
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["--replication-limit", val])
                        continue
                    if flag == "-v":
                        if idx >= len(rest):
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["-v", managed(rest[idx])])
                        idx += 1
                    elif flag.startswith("-v") and len(flag) > 2:
                        args.extend(["-v", managed(flag[2:])])
                    elif flag == "-y":
                        if idx >= len(rest):
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["-y", managed(rest[idx])])
                        idx += 1
                    elif flag.startswith("-y") and len(flag) > 2:
                        args.extend(["-y", managed(flag[2:])])
                    elif flag.startswith("+libext+") or flag.startswith(lang_ext_prefixes):
                        args.append(flag)
                    elif flag.startswith("+incdir+"):
                        dirs = [d for d in flag[8:].split("+") if d]
                        if not dirs:
                            self.unsupported("C# standalone option " + flag)
                            return
                        for d in dirs:
                            args.extend(["-I", managed(d)])
                    elif flag == "-I":
                        if idx >= len(rest):
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["-I", managed(rest[idx])])
                        idx += 1
                    elif flag.startswith("-I") and len(flag) > 2:
                        args.extend(["-I", managed(flag[2:])])
                    elif flag.startswith("+define+"):
                        defs = [d for d in flag[8:].split("+") if d]
                        if not defs:
                            self.unsupported("C# standalone option " + flag)
                            return
                        for d in defs:
                            args.extend(["-D", d])
                    elif flag in ("-D", "--D"):
                        if idx >= len(rest):
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["-D", rest[idx]])
                        idx += 1
                    elif flag.startswith("--D") and len(flag) > 3:
                        args.extend(["-D", flag[3:]])
                    elif flag.startswith("-D") and len(flag) > 2:
                        args.extend(["-D", flag[2:]])
                    elif flag == "-U":
                        if idx >= len(rest):
                            self.unsupported("C# standalone option " + flag)
                            return
                        args.extend(["-U", rest[idx]])
                        idx += 1
                    elif flag.startswith("-U") and len(flag) > 2:
                        args.extend(["-U", flag[2:]])
                    elif flag.endswith((".v", ".sv", ".vh", ".svh", ".vg")) or source_config(flag):
                        args.append(managed(flag) if os.path.isabs(flag) else flag)
                    elif flag.endswith(dpi_exts):
                        continue
                    else:
                        self.unsupported("C# standalone option " + flag)
                        return
                # The worker and CLI share a working directory, including
                # Windows dotnet under WSL. SourceManager keeps the spelling
                # passed here for diagnostics and canonicalizes I/O separately.
                # Only absolute host paths require transport conversion.
                source = os.fspath(p["top_filename"])
                if has_work_opt:
                    args.extend(["--work", "work"])
                args.append(managed(source) if os.path.isabs(source) else source)
                if no_timing_opt:
                    args.append("--no-timing")
                if refusal:
                    # The wording differs from Verilator's, so compare which
                    # lines are refused and why instead of the golden's text.
                    log = self.compile_log_filename
                    if faults and all(any(re.search(text, m) for text in LINT_SOURCE.values())
                                      for messages in faults.values() for m in messages):
                        args.append("--lint")
                    self.step("diagnostic", 300, args, log, fails=True)
                    reason = refusal_mismatch(Path(log).read_text(encoding="utf-8", errors="replace"), faults)
                    if reason or graph.exists():
                        self.error("VSIM_REFUSAL: " + (reason or "a refused source left a packed graph"))
                    self.events[-1]["diagnostic"] = "illegal-source"
                    if faults:
                        self.events[-1]["golden_sha256"] = digest(p["expect_filename"])
                    self.refused = True
                    return
                if limit_check:
                    log = self.compile_log_filename
                    self.step("diagnostic", 300, [*args, *options], log, fails=True,
                              expect_filename=p["expect_filename"])
                    if graph.exists() or not Path(log).read_text().startswith("%Warning-CONSTRAINTIGN: "):
                        self.error("Missing fatal reduction diagnostic or unexpected packed graph")
                    self.events[-1]["diagnostic"] = "CONSTRAINTIGN"
                    self.events[-1]["golden_sha256"] = digest(p["expect_filename"])
                    return
                if projection:
                    # Each pinned worker owns one driver process. Export the key
                    # only to elaboration, restoring both values even on failure.
                    names = ("VFE_PROTECT_KEY", "WSLENV")
                    previous = {name: os.environ.get(name) for name in names}
                    try:
                        os.environ[names[0]] = projection
                        if dotnet.endswith(".exe"):
                            inherited = [part for part in (previous["WSLENV"] or "").split(":")
                                         if part and part.split("/")[0] != names[0]]
                            os.environ["WSLENV"] = ":".join([names[0], *inherited])
                        self.step("elaborate", 300, [*args, "--protect-ids"], str(out / "elaborate.log"))
                    finally:
                        for name, old in previous.items():
                            if old is None:
                                os.environ.pop(name, None)
                            else:
                                os.environ[name] = old
                else:
                    # Some drivers give their golden to Verilator alone and only build
                    # the source elsewhere. Refusing what that golden refuses is a match.
                    golden = getattr(self, "golden_filename", None)
                    other = {} if p.get("expect_filename") or self.limit_golden else golden_refusals(golden)
                    log = out / "elaborate.log"
                    try:
                        self.step("elaborate", 300, args, str(log))
                    except Exception:
                        if self.known_refusal(1, log, graph):
                            return
                        if (not other or self.velosim_status != 1 or graph.exists() or refusal_mismatch(
                                log.read_text(encoding="utf-8", errors="replace"), other)):
                            raise
                        self.errors = None
                        self.phase = "driver"
                        self.events[-1].update(diagnostic="illegal-source", golden_sha256=digest(golden))
                        self.refused = True
                        return
                    if self.name in MESSAGES:
                        text = log.read_text(encoding="utf-8", errors="replace").strip()
                        if text != MESSAGES[self.name]:
                            self.error("VSIM_ORACLE: not the recorded message: " + text[:300])
                        self.accepted.append(text)
                if range_preference:
                    self.events[-1]["range_policy"] = "verilator-only-preference"
                if "-Wno-CONSTRAINTIGN" in options:
                    self.events[-1]["constraint_policy"] = "reject-unsupported"
                generate = [os.environ["VELOSIM_CSHARP_READER"], str(graph), str(out / "Vt.h")]
                # Verilator inlines such logic into the process that reads it.
                generate.append("--settle-reads")
                runtime = ["-I" + os.environ["VELOSIM_CSHARP_RUNTIME"]]
                if self.name in FOUR_STATE:
                    generate.append("--four-state")
                    self.four_state = True
                if self.name in EARLY_DISABLE:
                    generate.append("--early-disable-iff")
                    self.events[-1]["disable_iff"] = "before-updates"
                if public_flat:
                    generate.append("--public-flat-rw")
                if has_trace:
                    generate.append("--trace")
                    runtime.extend(["-DVS_TRACE=1", "-DVS_TRACE_FILE=" + json.dumps(str(self.trace_filename))])
                if no_timing_opt:
                    generate.append("--no-timing")
                if timescale is not None:
                    generate.extend(["--timescale", timescale])
                if timescale_override is not None:
                    generate.extend(["--timescale-override", timescale_override])
                if no_assert_case:
                    generate.append("--no-assert-case")
                if no_assert:
                    generate.append("--no-assert")
                if assert_case_opt:
                    generate.append("--assert-case")
                if no_stop_fail:
                    generate.append("--no-stop-fail")
                if x_initial_edge:
                    generate.append("--x-initial-edge")
                if autoflush_opt:
                    generate.append("--autoflush")
                if self_driven:
                    generate.append("--self-driven")
                    if model_name:
                        generate.extend(["--model-name", model_name])
                generate.extend(coverage)
                if x_assign_mode is not None:
                    generate.extend(["--x-assign", x_assign_mode])
                if x_initial_mode is not None:
                    generate.extend(["--x-initial", x_initial_mode])
                dpi_header = out / (self.vm_prefix + "__Dpi.h")
                # A driver can also look for the header of a design that brings no C code.
                shows_header = '"__Dpi.h"' in Path(self.py_filename).read_text(encoding="utf-8")
                if dpi_sources or unlinked or shows_header:
                    generate.extend(["--dpi-hdr", str(dpi_header)])
                if keep_calls and not no_inline:
                    runtime.append("-fno-inline")
                if no_inline:
                    # The class fragments inspected by upstream scripts are
                    # compiled directly, in their original enclosing scope.
                    generate.extend(["--no-inline", self.vm_prefix + "__" + out.name, self.obj_dir])
                    runtime.extend(["-fno-inline", "-I" + str(self.obj_dir)])
                elif not public_flat and not lint:
                    # Expose the actual untimed startup body to source-inspection
                    # contracts. Include it at its lexical execution site.
                    startup = self.vm_prefix + "___024root__" + out.name + "__Slow.cpp"
                    generate.extend(["--split-initial", startup, self.obj_dir])
                    runtime.append("-I" + str(self.obj_dir))
                # A repeated compile replaces its own report, as Verilator does.
                for report, option, path in (
                        ("stats", "--stats", Path(self.obj_dir, self.vm_prefix + "__stats.txt")),
                        ("json", "--make-json", Path(self.obj_dir, self.vm_prefix + ".json"))):
                    if report in reports:
                        path.unlink(missing_ok=True)
                        generate.extend([option, str(path)])
                if savable:
                    generate.append("--savable")
                try:
                    self.step("generate", 300, generate, self.compile_log_filename)
                except Exception:
                    if self.known_refusal(4, self.compile_log_filename, out / "Vt.h"):
                        return
                    raise
                if header_dir is not None:
                    header_dir.mkdir(parents=True, exist_ok=True)
                    shutil.copy(dpi_header, header_dir)
                    return
                # A driver that stops before linking may import C functions it never defines.
                headers_only = (unlinked and not dpi_sources and dpi_header.is_file()
                                and "// Imports" in dpi_header.read_text(encoding="utf-8"))
                if headers_only or shows_header:
                    shutil.copy(dpi_header, self.obj_dir)
                if "--split-initial" in generate:
                    part = Path(self.obj_dir) / startup
                    if part.is_file():
                        self.events[-1]["initial_source_sha256"] = digest(part)
                if keep_calls and not no_inline:
                    self.events[-1]["function_inlining"] = "disabled"
                if lint or headers_only:
                    # Check the generated model too. Never create a binary,
                    # synthesize a run verdict or reuse a previous executable.
                    unit = out / "lint.cpp"
                    unit.write_text('#include "Vt.h"\n', encoding="utf-8")
                    self.step("lint", 900, ["clang++-19", "-std=c++20", "-fsyntax-only",
                              "-pthread", *runtime, str(unit)], str(out / "lint.log"))
                    return
            else:
                self.step("generate", 300, ["./velosim_cc", "--cc", "--verilator-compat",
                          "--threads", "1", "--prefix", "Vt", "--Mdir", str(out),
                          *flags, p["top_filename"]], self.compile_log_filename,
                          expect_filename=p.get("expect_filename"))
            dpi_objs = []
            dpi_defs = ["-DVERILATOR"] if dpi_sources else []
            # Upstream compiles user C code with the driver's own name defined.
            dpi_name = "-D" + self.name.upper()
            if dpi_sources:
                (out / "verilated.h").write_text('#pragma once\n#include "velosim_verilated.hpp"\n', encoding="utf-8")
            for di, dsrc in enumerate(dpi_sources):
                dobj = str(out / f"dpi_{di}.o")
                cc = ["clang-19", "-O3"] if dsrc.endswith(".c") else ["clang++-19", "-std=c++20", "-O3"]
                self.step("dpi", 900, ["env", "TMPDIR=" + str(out.resolve()), *cc, "-c",
                          "-DVERILATOR", dpi_name, "-I" + str(out), *runtime, dsrc, "-o", dobj], str(out / f"dpi_{di}.log"))
                dpi_objs.append(dobj)
            binary = str(out / "Vt")
            coverage_defs = []
            if coverage:
                # A generated main leaves the file name to the run. The wrapper's main names it.
                name = "" if self_driven else self.coverage_filename
                coverage_defs = [f"-DVS_COVERAGE_FILE=\"{name}\"", f"-DVS_COVERAGE_PER_INSTANCE={int(per_instance)}"]
            # A shared /tmp made temporary-object failures hard to attribute.
            # Keep compiler scratch files inside this invocation's fresh build.
            native = (900, ["env", "TMPDIR=" + str(out.resolve()),
                      "clang++-19", "-std=c++20", "-O3", "-fvectorize",
                      "-fslp-vectorize", *(velosim_vpi.cpu_flags() if velosim_vpi else []), "-pthread", "-I" + str(out), *runtime, *dpi_defs, *coverage_defs,
                      f"-DVS_TIMING_LOOP={int((timed and not no_timing_opt) or self_driven)}", f"-DVS_SELF_DRIVEN={int(self_driven)}",
                      f"-DVS_SIM_TIME={limit}ULL",
                      *([f"-DVS_RUNTIME_TIMEOUT={runtime_timeout}"] if runtime_timeout else []),
                      f"-DVS_MULT={scale}ULL",
                      *([f'-DVS_SAVE_FILE="{self.obj_dir}/saved.vltsv"'] if savable else []), "upstream_host.cpp", *dpi_objs,
                      "-o", binary], str(out / "native.log"))
            if translate_only:
                self.translated = native
                return
            if cmake and velosim_sc:
                # The driver asks for a CMake build and looks for its cache in the test's own folder.
                command = native[1][native[1].index("clang++-19") + 1:native[1].index("upstream_host.cpp")]
                flags = [word for word in command if not word.startswith("-I")]
                includes = [Path(word[2:]).resolve() for word in command if word.startswith("-I")]
                project = velosim_sc.cmake_project([Path("upstream_host.cpp").resolve()], includes, [],
                                                   [Path(obj).resolve() for obj in dpi_objs], flags)
                tree = Path(self.obj_dir)
                (tree / "CMakeCache.txt").unlink(missing_ok=True)
                self.binary = str(velosim_sc.build_with_cmake(self, project, out, tree))
                return
            at = native[1].index("clang++-19")
            native[1][at:at] = velosim_builds.divided(out / "Vt.h")
            self.step("native", *native)
            self.binary = binary

        def run(self, **kwargs):
            if "VELOSIM_CSHARP_CLI" in os.environ and velosim_builds.leave_out(self, kwargs["cmd"]):
                return False
            # Drivers call Verilator's coverage tool by its path. VeloSim has its own.
            if kwargs.get("verilator_run") and kwargs["cmd"][0].endswith("/bin/verilator_coverage"):
                tool = Path(os.environ.get("VELOSIM_CSHARP_READER", "")).with_name("velosim_coverage")
                if not tool.is_file():
                    self.unsupported("coverage tool missing next to the reader")
                    return False
                kwargs["cmd"] = [str(tool), *kwargs["cmd"][1:]]
            return base.run(self, **kwargs)

        def execute(self, **kwargs):
            p = {**vars(self), **kwargs}
            # There is nothing to run after the refusal that the golden calls for.
            if self.refused:
                return
            placement = pinned_environment(p.get("run_env"))
            if not self.binary or (p.get("use_libvpi") and not self.vpi_linked) or placement is None or p.get("executable"):
                self.unsupported("custom execution environment or missing binary")
            flags = [x for group in p["all_run_flags"] for x in shlex.split(group)]
            fails = p.get("fails", False)
            # Drivers write fails=test.vlt_all, which is false in this scenario
            # even though the golden records a fatal stop. Take the expectation
            # from the golden: the exact log and exit status 1 are both required.
            # Without a golden, the driver's own fails=test.vlt_all still asks for
            # exit status 1.
            unrecorded_stop = isinstance(fails, VltAll) and not p.get("expect_filename")
            expected_stop = ("VELOSIM_CSHARP_CLI" in os.environ and not fails
                             and (unrecorded_stop or golden_aborts(p.get("expect_filename"))))
            bug = VERILATOR_BUG_GOLDENS.get(self.name) if expected_stop else None
            if bug:
                expected_stop = False
                p.update(expect_filename=None, check_finished=True)
            fails = fails or expected_stop
            check = p.get("check_finished", False)
            if self.name in OUTPUTS and "VELOSIM_CSHARP_CLI" in os.environ:
                self.tolerated = []
            try:
                self.step("simulate", 120, [*placement, self.binary, *flags], p.get("logfile", self.run_log_filename),
                          check_finished=not fails if check is None else check,
                          expect_filename=p.get("expect_filename"), fails=fails,
                          aslr_off=p.get("aslr_off", False), tee=p.get("tee", True))
            finally:
                tolerated, self.tolerated = self.tolerated, None
            if tolerated:
                self.run_past_stops(tolerated)
            if expected_stop:
                self.events[-1]["expected_stop"] = "driver" if unrecorded_stop else "golden"
            if bug:
                self.events[-1]["verilator_bug_golden"] = bug

        def passes(self, *args, **kwargs):
            # Some drivers run their failing check only when test.vlt_all is
            # true. Building the model alone must not count as that check.
            golden = getattr(self, "golden_filename", None)
            if ("VELOSIM_CSHARP_CLI" in os.environ and self.top_filename in SELF_WAKING
                    and self.binary and not self.errors):
                # The golden records Verilator's limit. Run the model for the
                # driver's usual time instead: it may print and change nothing.
                log = self.obj_dir + "/self_waking.log"
                # The host returns 3 at the time limit, since nothing calls $finish.
                self.step("simulate", 120, ["sh", "-c", '"$0"; test $? -eq 3', self.binary], log, check_finished=False)
                text = Path(log).read_text(encoding="utf-8", errors="replace")
                if text.strip() != "NO_FINISH":
                    self.error("VSIM_ORACLE: self-waking process ran: " + text[:200])
                    return
                self.limit_golden = digest(golden)
                if self.name in DIFFERENCES:
                    self.accepted.append("the design settles before Verilator's iteration limit")
            if ("VELOSIM_CSHARP_CLI" in os.environ and golden_aborts(golden) and not self.limit_golden
                    and not any(event["checks"].get("expect_filename") == golden
                                or event.get("verilator_bug_golden")
                                for event in self.events)):
                self.error("VSIM_ORACLE: expected fatal stop was never simulated")
                return
            internal = self.verilator_internals or vacuous(self.name)
            if internal or self.accepted:
                # Upstream records a golden mismatch here without raising.
                if getattr(self, "errors_keep_going", None):
                    self.error(self.errors_keep_going)
                if not self.binary and not self.refused:
                    self.error("VSIM_ORACLE: no model behind the skipped check")
                if (self.name not in BUILD_ONLY | ENDLESS
                        and not self.refused and not any(event["phase"] == "simulate" for event in self.events)):
                    self.execute()
                if internal:
                    self.not_applicable = True
                    self.skip("Not applicable: " + INTERNALS[self.name][0])
                self.differs = True
                self.skip("Differs on purpose: " + DIFFERENCES[self.name][0])
            super().passes(*args, **kwargs)

    namespace["VlTest"] = Simulator


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def prepare():
    """Create a sibling entry point without editing driver.py or any tests."""
    if digest("driver.py") != "c97edacc50420ec67fb4ceebde7d3c52ba13db3cecb074088ad039a9be108a73":
        raise ValueError("expected v5.050 driver.py")
    if digest("input.vc") != "bb49c025a5101f458904e3a1408ed74f6d2a604ae7d6ecaf987e0d40a3cd9e00":
        raise ValueError("unexpected defaults")
    src = Path("driver.py").read_text()
    for anchor, addition in [
        ("    if not Arg_Tests:  # Run everything",
         "    if not Arg_Tests and 'velosim' in Args.scenarios:\n"
         "        velosim_backend.require_gate_dependencies()\n"),
        # Capture the waitpid signal before the driver conflates low wait
        # words with normal exit statuses. Keep its original checks intact.
        ("\n        else:\n            # Do not redirect output when using an interactive debugger",
         "                self.velosim_signal = os.WTERMSIG(rc) if os.WIFSIGNALED(rc) else None\n"),
        ("if __name__ == '__main__':", "import velosim_backend\nvelosim_backend.install(globals())\n\n"),
        ("        if entering:\n            print(\"driver: Leaving", "        self.velosim_status = status\n")]:
        if src.count(anchor) != 1:
            raise ValueError(anchor)
        src = src.replace(anchor, addition + anchor)
    with open("velosim_driver.py", "x") as dest:
        dest.write(src)


if __name__ == "__main__":
    prepare()
