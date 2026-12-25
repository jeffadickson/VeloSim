"""C++ applications for the C# path: --vpi models, linked applications and drivers that bring their own main().

velosim_backend.Simulator.compile() hands over every request that names --vpi or links a main program of its own. The option list here is closed: a
switch that is not known to be harmless or supported makes the driver fail as unsupported.
"""
from pathlib import Path
import os
import platform
import re
import shlex
import subprocess

import velosim_builds

SOURCES = (".c", ".cpp", ".cc", ".cxx")
HDL = (".v", ".sv", ".vh", ".svh", ".vg")
# Accepted without effect: warning policy, names inside Verilator's own output, optimizer and build tuning.
IGNORED = {"--no-l2name", "-no-l2name", "--timing", "--cc", "-fno-inline", "--fno-inline", "--assert", "-fno-dfg", "--no-json-edit-nums"}
LANGUAGES = {"1364-1995", "1364-2001", "1364-2005", "1800-2005", "1800-2009", "1800-2012", "1800-2017", "1800-2023"}
IGNORED_OPERAND = {"--build-jobs": r"[0-9]+", "--output-groups": r"[0-9]+", "--CFLAGS": r"-O[0-3s]", "-CFLAGS": r"-O[0-3s]"}
RULES = {"public_flat_rw": "flat_rw", "public": "flat_rw", "public_flat_rd": "flat_rd", "public_flat": "flat_rw",
         "forceable": "forceable", "public_module": "module"}


class Refused(Exception):
    pass


def cpu_flags():
    """The compiler option for VELOSIM_CPU: native, portable (the default here) or a CPU name such as x86-64-v3 or apple-m1."""
    cpu = os.environ.get("VELOSIM_CPU") or "portable"
    if cpu == "portable":
        return []
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._+-]*", cpu):
        raise SystemExit(f"VSIM_INFRA_CPU unsupported VELOSIM_CPU {cpu!r}")
    # On ARM, -march= takes only architectures, such as armv8.4-a, and -mcpu= the names of processors.
    arm = platform.machine().lower() in ("aarch64", "arm64") and not cpu.startswith("armv")
    return [("-mcpu=" if arm else "-march=") + cpu]


def words(groups):
    return [word for group in groups or [] for word in shlex.split(group)]


def wanted(p):
    given = words(p.get("verilator_flags2")) + words(p.get("v_flags2"))
    return "--vpi" in given or ("--exe" in given and "--main" not in given and not p["make_main"])


def escape(text):
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")


def unescape(text):
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t", "r": "\r"}.get(m[1], m[1]), text)


def control_rules(path, formats=None):
    """Translate the visibility directives of a Verilator control file; refuse any other directive.

    `formats` receives the subroutine arguments that take a format and its values.
    """
    text = re.sub(r"//[^\n]*|/\*.*?\*/", "", Path(path).read_text(encoding="utf-8"), flags=re.S)
    lines = [line.strip() for line in text.splitlines() if line.strip()]
    if lines[:1] != ["`verilator_config"]:
        raise Refused("control file " + path)
    out = []
    for line in lines[1:]:
        m = re.fullmatch(r'sformat\s+-task\s+"(\w+)"\s+-var\s+"(\w+)"', line)
        if m and formats is not None:
            formats.append(f"{m[1]}.{m[2]}")
            continue
        m = re.fullmatch(r'(\w+)\s+-module\s+"([^"]*)"(?:\s+-(?:var|param)\s+"([^"]*)")?(?:\s+@\s*\([^)]*\))?', line)
        kind = RULES.get(m[1]) if m else None
        if kind is None or (kind == "module") != (m[3] is None):
            raise Refused("control directive " + line)
        out.append("\t".join(("rule", kind, escape(m[2]), escape(m[3] or ""))))
    return out


class Request:
    """The parsed options of one compile() call."""

    def __init__(self, p):
        self.frontend, self.reader, self.sources, self.rules = [], [], [], []
        self.exe = self.binary = self.trace = False
        self.prefix = None
        self.link = []
        self.defines = []
        for word in words(p.get("make_flags")):
            m = re.fullmatch(r"CPPFLAGS_ADD=(-D\w+(?:=\w+)?)", word)
            if m:
                self.defines.append(m[1])
            elif word not in ("VM_PARALLEL_BUILDS=0", "VM_PARALLEL_BUILDS=1"):
                raise Refused("make option " + word)
        given = words(p["v_flags"])
        if given[:2] != ["-f", "input.vc"]:
            raise Refused("input prefix")
        rest = iter(given[2:] + words(p["verilator_flags2"]) + words(p["v_flags2"]) + words(p["v_other_filenames"]))
        for word in rest:
            self.option(word, rest)

    def option(self, word, rest):
        def operand():
            value = next(rest, "")
            if not value:
                raise Refused("missing operand of " + word)
            return value

        if word in IGNORED or re.fullmatch(r"--?Wno-[A-Z0-9]+", word) and word.lstrip("-") != "Wno-fatal":
            return
        if word in IGNORED_OPERAND:
            value = operand()
            if not re.fullmatch(IGNORED_OPERAND[word], value):
                raise Refused(f"option {word} {value}")
        elif word == "--vpi":
            pass
        elif word == "--exe":
            self.exe = True
        elif word == "--binary":
            self.binary = True
        elif word in ("--trace", "--trace-vcd"):
            self.trace = True
        elif word in ("--public-flat-rw", "--public-params", "--public-ignore"):
            self.reader.append(word)
        elif word == "--public-depth":
            value = operand()
            if not re.fullmatch(r"[0-9]{1,4}", value):
                raise Refused("option --public-depth " + value)
            self.reader.extend((word, value))
        elif word == "--prefix":
            self.prefix = operand()
            if not re.fullmatch(r"[A-Za-z_]\w*", self.prefix):
                raise Refused("option --prefix " + self.prefix)
        elif word in ("-LDFLAGS", "--LDFLAGS"):
            for flag in shlex.split(operand()):
                if flag not in ("-ldl", "-rdynamic"):
                    raise Refused("link option " + flag)
                self.link.append(flag)
        elif word in ("-language", "--language"):
            value = operand()
            if value not in LANGUAGES:
                raise Refused("option --language " + value)
            self.frontend.extend(("--language", value))
        elif word == "-y":
            self.frontend.extend((word, operand()))
        elif word.startswith("+define+"):
            for define in filter(None, word[8:].split("+")):
                self.frontend.extend(("-D", define))
        elif word.startswith("+incdir+"):
            for path in filter(None, word[8:].split("+")):
                self.frontend.extend(("-I", path))
        elif re.fullmatch(r"-D\w.*", word):
            self.frontend.extend(("-D", word[2:]))
        elif word.startswith(("-", "+")):
            raise Refused("option " + word)
        elif word.endswith(".vlt"):
            formats = []
            self.rules.extend(control_rules(word, formats))
            for argument in formats:
                self.frontend.extend(("--format-argument", argument))
        elif word.endswith(SOURCES):
            if word not in self.sources:
                self.sources.append(word)
        elif word.endswith(HDL):
            self.frontend.append(word)
        else:
            raise Refused("argument " + word)


def write_headers(out, prefix):
    """Give application sources the header names that Verilator generates or installs."""
    for name in ("verilated.h", "verilated_vpi.h", "verilated_vcd_c.h", "verilated_syms.h", "verilated_imp.h",
                 "verilatedos.h", "verilated_dpi.h"):
        (out / name).write_text('#pragma once\n#include "velosim_verilated.hpp"\nusing namespace std::literals;\n', encoding="utf-8")
    for name in ("vpi_user.h", "sv_vpi_user.h"):
        (out / name).write_text('#pragma once\n#include "velosim_vpi_decls.h"\n', encoding="utf-8")
    if prefix != "Vt":
        (out / (prefix + ".h")).write_text(f'#pragma once\n#include "Vt.h"\nusing {prefix} = Vt;\n', encoding="utf-8")
    # The model itself carries the names that Verilator keeps in a separate root class.
    (out / (prefix + "___024root.h")).write_text(f'#pragma once\n#include "{prefix}.h"\n', encoding="utf-8")


def compile(test, p):  # pylint: disable=redefined-builtin
    """Build the model, the driver's C++ sources and, when it has none of its own, a main program."""
    try:
        request = Request(p)
        if p.get("fails") or p.get("expect_filename") or p.get("verilator_flags3") or p.get("driver_verilator_flags"):
            raise Refused("compile expectation")
        if p.get("save_time"):
            raise Refused("saved models")
        if request.exe and request.binary:
            raise Refused("--exe with --binary")
        own_main = request.exe and not p["make_main"]
        if own_main and not any(re.search(r"^int\s+main\s*\(", Path(s).read_text(encoding="utf-8"), re.M)
                                for s in request.sources):
            raise Refused("--exe without a main program")
        if not own_main and not request.binary and not (p["make_main"] and p["make_top_shell"]):
            raise Refused("model without a main program")
    except (Refused, OSError, UnicodeError) as reason:
        test.unsupported(f"application contract: {reason}")
        return

    def managed(path):
        path = str(Path(path).resolve())
        if dotnet.endswith(".exe"):
            return subprocess.check_output(["wslpath", "-w", path], text=True, timeout=30).strip()
        return path

    dotnet = os.environ.get("VELOSIM_CSHARP_DOTNET", "dotnet")
    prefix = request.prefix or test.vm_prefix
    out = Path(test.obj_dir, f"build{len(test.events)}")
    out.mkdir()  # Refuse stale artifacts, including after a failed compile.
    graph, comments = out / "source.uhdm", out / "source.meta"
    elaborate = [dotnet, managed(os.environ["VELOSIM_CSHARP_CLI"]), "--no-skip-identical",
                 "--uhdm", managed(graph), "--metacomments", managed(comments), "--unrounded-time-literals",
                 "-I", managed("t"), "-y", managed("t"), "+libext+.v"]
    # Both halves of the design see VERILATOR, as in every driver that compiles C++ of its own (QUAL-459).
    elaborate += ["-D", "VERILATOR", "-D", "verilator", *request.frontend, os.fspath(p["top_filename"])]
    test.step("elaborate", 300, elaborate, str(out / "elaborate.log"))

    # The applications ask for the simulator's name and take their Verilator branch on that answer, just as their
    # sources do on -DVERILATOR.
    generate = [os.environ["VELOSIM_CSHARP_READER"], str(graph), str(out / "Vt.h"), "--vpi", "Verilator",
                "--metacomments", str(comments), "--dpi-hdr", str(out / (prefix + "__Dpi.h")), *request.reader]
    if request.rules:
        rules = out / "control.rules"
        rules.write_text("\n".join(request.rules) + "\n", encoding="utf-8")
        generate += ["--vpi-rules", str(rules)]
    if request.trace:
        generate.append("--trace")
    if own_main or request.binary:
        generate.append("--self-driven")  # These mains leave the model unnamed.
    if own_main:
        generate.append("--root-access")
    test.step("generate", 300, generate, test.compile_log_filename)
    write_headers(out, prefix)

    common = ["env", "TMPDIR=" + str(out.resolve()), "clang++-19", "-std=c++20", "-O2", *cpu_flags(), "-pthread", "-I" + str(out),
              "-I" + os.environ["VELOSIM_CSHARP_RUNTIME"], "-DVERILATOR=1", "-DVELOSIM_VPI_OBJECTS",
              "-DVM_PREFIX=" + prefix, f"-DVM_PREFIX_INCLUDE=<{prefix}.h>",
              f"-DVM_PREFIX_ROOT_INCLUDE=<{prefix}___024root.h>", "-DTEST_OBJ_DIR=" + str(test.obj_dir),
              f"-DVM_TRACE={int(request.trace)}", "-DVM_TRACE_FST=0", "-DVM_COVERAGE=0", "-DVM_SC=0",
              "-D" + test.name.upper(), *request.defines]
    if own_main or request.binary:
        # A driver's main() does not ask the model whether it failed, so a failure has to end the process.
        common.append("-DVELOSIM_STOP_EXITS")
    # Verilator puts the C++ after `systemc_implementation in a source file of the model.
    blocks = [line.split("\t", 2)[2] for line in comments.read_text(encoding="utf-8").splitlines()
              if line.startswith("block\timplementation\t")]
    if blocks:
        implementation = out / "implementation.cpp"
        implementation.write_text('#include "Vt.h"\n' + "\n".join(map(unescape, blocks)), encoding="utf-8")
        request.sources.append(str(implementation))
    objects = []
    for index, source in enumerate(request.sources):
        objects.append(str(out / f"app_{index}.o"))
        source = test.application_source(source)
        include = [] if Path(source).parent == Path("t") else ["-It"]
        test.step("application", 900, [*common, *include, "-c", source, "-o", objects[-1]], str(out / f"app_{index}.log"))
    host = []
    if request.binary:
        host = ["-DVS_VPI_HOST=1", "upstream_host.cpp"]
    elif not own_main:
        limit, scale = p["sim_time"], round(p["main_time_multiplier"])
        if limit <= 0 or not 0 < scale < 2**63 or (limit + 5) * scale >= 2**64:
            test.unsupported("invalid host timing parameters")
            return
        host = ["-DVS_TIMING_LOOP=0", "-DVS_SELF_DRIVEN=0", f"-DVS_SIM_TIME={limit}ULL", f"-DVS_MULT={scale}ULL", "upstream_host.cpp"]
        if request.trace:
            host += ["-DVS_TRACE=1", f'-DVS_TRACE_FILE="{test.trace_filename}"']
    binary = str(out / "Vt")
    # Without a host the application's objects already contain the model.
    at = common.index("clang++-19")
    tool = velosim_builds.divided(out / "Vt.h") if host else []
    test.step("native", 900, [*common[:at], *tool, *common[at:], *host, *objects, *request.link, "-o", binary], str(out / "native.log"))
    if p["make_pli"] and "-ldl" in request.link:
        # This driver's main() opens the application at run time instead of using the linked copy.
        test.step("library", 900, [*common, "-DIS_VPI", "-fPIC", "-shared", test.pli_filename,
                                   "-o", str(Path(test.obj_dir, "libvpi.so"))], str(out / "library.log"))
    test.vpi_linked = True
    test.binary = binary
