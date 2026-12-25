"""SystemC drivers for the C# path: a generated SystemC module, linked with the installed SystemC library.

velosim_backend.Simulator.compile() hands over every request that names --sc. The program around the module is the
driver's own sc_main(), or the one that the unmodified upstream driver.py writes. As in velosim_vpi, the option list is
closed: a switch that is not known to be harmless or supported makes the driver fail as unsupported.
"""
from pathlib import Path
import os
import platform
import re
import subprocess

import velosim_builds
import velosim_vpi
from velosim_vpi import Refused, words

# Accepted without effect: optimizer choices and the layout of names in waveforms.
IGNORED = {"-fno-slice", "--trace-structs"}
PINS = {"--pins-sc-uint", "--pins-sc-uint-bool", "--pins-sc-biguint", "--pins-uint8"}
COVERAGE = {"--coverage-line", "--coverage-toggle", "--coverage-user"}


def wanted(p):
    given = words(p.get("verilator_flags2")) + words(p.get("v_flags2"))
    return any(word in ("--sc", "-sc") for word in given)


class Library:
    """The installed SystemC library, found through Verilator's own variables or in the usual places."""

    def __init__(self, environ=None):
        env = os.environ if environ is None else environ
        root = env.get("SYSTEMC")
        includes = [env.get("SYSTEMC_INCLUDE"), root and root + "/include", "/usr/include", "/usr/local/include"]
        multiarch = platform.machine() + "-linux-gnu"
        libraries = [env.get("SYSTEMC_LIBDIR"), root and root + "/lib", root and root + "/lib-linux64",
                     "/usr/lib/" + multiarch, "/usr/lib", "/usr/local/lib"]
        self.include = next((d for d in includes if d and Path(d, "systemc").is_file()), None)
        self.path = next((Path(d, name) for d in libraries if d for name in ("libsystemc.so", "libsystemc.a")
                          if Path(d, name).is_file()), None)
        if not self.include or not self.path:
            raise Refused("SystemC library not installed")
        # SystemC refuses to link unless the program names the C++ standard that the library was built for.
        standard = re.search(rb"sc_api_version_\w*?cxx(\d{6})L", self.path.read_bytes())
        self.defines = ["-DSC_CPLUSPLUS=" + standard[1].decode() + "L"] if standard else []


def announce():
    """Let drivers that skip without SystemC run when this simulator has it, whatever an installed Verilator says."""
    try:
        Library()
    except (Refused, OSError):
        return
    os.environ.setdefault("CFG_HAVE_SYSTEMC", "1")


class Request(velosim_vpi.Request):
    """The options of one compile() call that asks for SystemC."""

    def __init__(self, p):
        self.stats = self.vpi = self.coverage = False
        super().__init__({"verilator_flags2": [], "v_flags2": [], **p})
        if self.binary:
            raise Refused("--binary with --sc")
        if self.prefix:
            raise Refused("option --prefix with --sc")

    def option(self, word, rest):
        name, equals, value = word.partition("=")
        if word in ("--sc", "-sc") or word in IGNORED:
            return
        if word == "--vpi":
            self.vpi = True
        elif word in PINS:
            self.reader.append(word)
        elif name in ("--pins-bv", "--timescale", "-timescale"):
            value = value if equals else next(rest, "")
            if not value or value.startswith("-"):
                raise Refused("missing operand of " + name)
            option = ("--" + name.lstrip("-"), value)
            self.reader.extend(option)
            if option[0] == "--timescale":
                self.frontend.extend(option)  # Time literals become numbers there.
        elif word in COVERAGE:
            self.coverage = True
            self.reader.append(word)
        elif word == "--stats":
            self.stats = True
        elif word == "-trace":
            self.trace = True
        elif word in ("-notrace", "--no-trace"):
            self.trace = False
        else:
            super().option(word, rest)


def cmake_project(sources, includes, defines, libraries, flags=()):
    """A CMake project that builds the program Vt from the generated model."""
    def quoted(items):
        return " ".join('"' + str(item).replace("\\", "/").replace('"', '\\"') + '"' for item in items)
    return (f"cmake_minimum_required(VERSION 3.13)\nproject(velosim_model LANGUAGES CXX)\nfind_package(Threads REQUIRED)\n"
            f"add_executable(Vt {quoted(sources)})\ntarget_compile_features(Vt PRIVATE cxx_std_20)\n"
            f"target_include_directories(Vt PRIVATE {quoted(includes)})\ntarget_compile_options(Vt PRIVATE {quoted([*flags, *defines])})\n"
            f"target_link_libraries(Vt PRIVATE {quoted(libraries)} Threads::Threads)\n")


def build_with_cmake(test, project, out, tree):
    """Configure and build the project in the folder `tree`, and return the program."""
    (out / "CMakeLists.txt").write_text(project, encoding="utf-8")
    test.step("configure", 300, ["cmake", "-S", str(out), "-B", str(tree), "-DCMAKE_CXX_COMPILER=clang++-19",
                                 "-DCMAKE_BUILD_TYPE=Release"], str(out / "configure.log"))
    test.step("native", 900, ["cmake", "--build", str(tree)], str(out / "native.log"))
    return tree / "Vt"


def compile(test, p):  # pylint: disable=redefined-builtin
    """Build the model, its SystemC module and the program around it."""
    try:
        request = Request(p)
        library = Library()
        if p.get("fails") or p.get("expect_filename") or p.get("verilator_flags3") or p.get("driver_verilator_flags"):
            raise Refused("compile expectation")
        if p.get("save_time") or p.get("timing_loop") or p["make_pli"]:
            raise Refused("host")
        own_main = request.exe and not p["make_main"]
        if own_main and not any(re.search(r"^int\s+sc_main\s*\(", Path(s).read_text(encoding="utf-8"), re.M)
                                for s in request.sources):
            raise Refused("--exe without a main program")
        # Without a build step the driver only asks for a module that a program could use.
        module_only = not own_main and not p["make_main"]
        if module_only and p.get("verilator_make_gmake", True):
            raise Refused("model without a main program")
    except (Refused, OSError, UnicodeError) as reason:
        test.unsupported(f"SystemC driver contract: {reason}")
        return

    def managed(path):
        path = str(Path(path).resolve())
        if dotnet.endswith(".exe"):
            return subprocess.check_output(["wslpath", "-w", path], text=True, timeout=30).strip()
        return path

    dotnet = os.environ.get("VELOSIM_CSHARP_DOTNET", "dotnet")
    prefix = test.vm_prefix
    out = Path(test.obj_dir, f"build{len(test.events)}")
    out.mkdir()  # Refuse stale artifacts, including after a failed compile.
    graph, comments = out / "source.uhdm", out / "source.meta"
    elaborate = [dotnet, managed(os.environ["VELOSIM_CSHARP_CLI"]), "--no-skip-identical", "--uhdm", managed(graph),
                 "--metacomments", managed(comments), "-I", managed("t"), "-y", managed("t"), "+libext+.v"]
    if request.sources:
        # Both halves of the design see VERILATOR, as in every driver that compiles C++ of its own (QUAL-459).
        elaborate += ["-D", "VERILATOR", "-D", "verilator"]
    elaborate += [*request.frontend, os.fspath(p["top_filename"])]
    test.step("elaborate", 300, elaborate, str(out / "elaborate.log"))

    generate = [os.environ["VELOSIM_CSHARP_READER"], str(graph), str(out / "Vt.h"),
                "--systemc", prefix, str(out / (prefix + ".h")), *request.reader]
    if request.vpi:
        generate += ["--vpi", "Verilator", "--metacomments", str(comments)]
    if request.trace:
        generate.append("--trace")
    if request.stats:
        stats = Path(test.obj_dir, prefix + "__stats.txt")
        stats.unlink(missing_ok=True)
        generate += ["--stats", str(stats)]
    test.step("generate", 300, generate, test.compile_log_filename)
    velosim_vpi.write_headers(out, "Vt")
    (out / "verilated_vcd_sc.h").write_text('#pragma once\n#include "velosim_systemc.hpp"\n', encoding="utf-8")

    includes = [out.resolve(), Path(os.environ["VELOSIM_CSHARP_RUNTIME"]).resolve(), Path(library.include)]
    defines = [*library.defines, "-DVERILATOR=1", "-DVM_PREFIX=" + prefix, f"-DVM_PREFIX_INCLUDE=<{prefix}.h>",
               "-DTEST_OBJ_DIR=" + str(test.obj_dir), f"-DVM_TRACE={int(request.trace)}", "-DVM_TRACE_FST=0",
               f"-DVM_COVERAGE={int(request.coverage)}", "-DVM_SC=1", "-D" + test.name.upper(), *request.defines]
    if request.vpi:
        defines.append("-DVELOSIM_VPI_OBJECTS")
    compiler = ["env", "TMPDIR=" + str(out.resolve()), "clang++-19", "-std=c++20", "-O2", *velosim_vpi.cpu_flags(), "-pthread",
                *("-I" + str(d) for d in includes if str(d) != "/usr/include"), *defines]
    if module_only:
        unit = out / "module.cpp"
        unit.write_text(f'#include "{prefix}.h"\nsc_core::sc_module* make() {{ return new {prefix}("top"); }}\n', encoding="utf-8")
        test.step("module", 900, [*compiler, "-c", str(unit), "-o", str(out / "module.o")], str(out / "module.log"))
        return
    sources = list(request.sources)
    if not own_main:
        # The settings that the upstream compile() derives from the options before it writes the program.
        test.sc, test.trace, test.trace_format, test.timing = True, request.trace, "vcd-sc", False
        test.savable, test.coverage = False, request.coverage
        test.pins_sc_uint_bool = "--pins-sc-uint-bool" in request.reader
        test.main_time_multiplier = p["main_time_multiplier"]
        test._make_main(False, p.get("main_top_name", "top"))  # pylint: disable=protected-access
        sources.append(test.main_filename)
    binary = out / "Vt"
    if p.get("verilator_make_cmake"):
        project = cmake_project([Path(s).resolve() for s in sources], [d for d in includes if str(d) != "/usr/include"],
                                defines, [library.path], velosim_vpi.cpu_flags())
        binary = build_with_cmake(test, project, out, out / "cmake")
    else:
        at = compiler.index("clang++-19")
        test.step("native", 900, [*compiler[:at], *velosim_builds.divided(out / "Vt.h"), *compiler[at:], *sources, str(library.path), "-Wl,-rpath," + str(library.path.parent),
                                  "-o", str(binary)], str(out / "native.log"))
    test.binary = str(binary)
