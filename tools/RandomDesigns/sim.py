"""Builds and runs one design as a VeloSim model and as a Verilator model.

Set in the environment:
    VFE        the front end, .../vfe-cs or .../vfe-cs.dll
    READER     the generator, .../velosim_csharp_uhdm
    VERILATOR  Verilator 5.050, .../bin/verilator (only for comparisons with Verilator)
    CXX        clang++ with C++20, by default clang++-19
    DOTNET     the .NET 11 program, by default dotnet
    VELOSIM_SOURCE  the VeloSim checkout with the headers, by default the one that holds this file
    WORK       a folder for scratch files and compiled headers, by default a folder in the system's temporary folder
"""
import fcntl, hashlib, os, re, resource, shutil, subprocess, sys, tempfile, threading
from pathlib import Path

ROOT = Path(os.environ.get("VELOSIM_SOURCE") or Path(__file__).resolve().parents[2])
RUNTIME = ROOT / "native/compiler"
HOST = ROOT / "tools/M10Qualification/upstream_host.cpp"
VFE, READER = os.environ.get("VFE", ""), os.environ.get("READER", "")
VERILATOR, CXX = os.environ.get("VERILATOR", "verilator"), os.environ.get("CXX", "clang++-19")
WORK = Path(os.environ.get("WORK", Path(tempfile.gettempdir()) / "velosim-random"))
FRONT_END = [os.environ.get("DOTNET", "dotnet"), VFE] if VFE.endswith(".dll") else [VFE]
RUN_SECONDS = 30   # for one run of a model
MEMORY = 4 << 30   # bytes for one compiler or model
CLOCKED = ["-DVS_TIMING_LOOP=1", "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL"]
SELF_DRIVEN = [*CLOCKED, "-DVS_SELF_DRIVEN=1"]
C_FUNCTIONS = Path(__file__).with_name("c_functions.cpp")
lock = threading.Lock()


def generator():
    """The command of the generator in generator/, which is built here when it is older than its source."""
    here = Path(__file__).with_name("generator"); dll = Path(os.environ.get("GENERATOR") or here / "bin/Release/net11.0/generator.dll"); dotnet = os.environ.get("DOTNET", "dotnet")
    old = lambda: not dll.exists() or dll.stat().st_mtime < max(f.stat().st_mtime for f in [*here.glob("*.cs"), *here.glob("*.csproj")])
    with lock:
        if "GENERATOR" not in os.environ and old():
            with open(here / ".lock", "w") as other:   # another process may be building it
                fcntl.flock(other, fcntl.LOCK_EX)
                if old():
                    made = subprocess.run([dotnet, "build", here, "-c", "Release", "--disable-build-servers", "-v", "q"], capture_output=True, text=True)
                    if made.returncode: sys.exit(f"The generator does not build:\n{made.stdout}{made.stderr}")
                    os.utime(dll)
    return [dotnet, dll]


def imported(folder):
    """The C functions, if the design imports them."""
    return [C_FUNCTIONS] if '"DPI-C"' in (Path(folder) / "t.sv").read_text() else []


def sh(command, folder, seconds, memory=True, **env):
    """The exit code (-99 after a timeout) and the output."""
    limit = (lambda: resource.setrlimit(resource.RLIMIT_AS, (MEMORY, MEMORY))) if memory else None
    try:
        p = subprocess.run([str(x) for x in command], cwd=folder, env=dict(os.environ, **env), capture_output=True, text=True,
                           errors="replace", timeout=seconds, preexec_fn=limit)
    except subprocess.TimeoutExpired:
        return -99, "TIMEOUT"
    return p.returncode, p.stdout + p.stderr


def compiled_header(name, text, flags):
    """Compiles headers once for all models, which saves most of a small model's build time. Returns compiler arguments."""
    state = [text, CXX, "instantiated", *flags, *(f"{f.name} {f.stat().st_mtime_ns} {f.stat().st_size}" for f in sorted(RUNTIME.glob("*.h*")))]
    folder = WORK / f"{name}-{hashlib.sha256(repr(state).encode()).hexdigest()[:12]}"
    pch, ready = folder / "all.pch", folder / "ready"
    if not ready.exists():
        folder.mkdir(parents=True, exist_ok=True)
        with lock, open(folder / "lock", "w") as file:   # other threads and other runs wait here
            fcntl.flock(file, fcntl.LOCK_EX)
            if not ready.exists():
                (folder / "all.h").write_text(text)
                for command in ([CXX, "-std=c++20", "-O0", "-pthread", "-w", *flags, "-x", "c++-header", "-Xclang", "-fmodules-codegen", "-fpch-instantiate-templates", folder / "all.h", "-o", pch],
                                [CXX, "-O0", "-pthread", "-w", "-c", pch, "-o", folder / "all.o"]):
                    code, out = sh(command, folder, 300)
                    if code: sys.exit(f"compiling {name} headers failed:\n{out[-2000:]}")
                ready.touch()
    return ["-include-pch", pch, folder / "all.o"]


def elaborate(folder):
    """Writes s.uhdm for t.sv. Returns None, or a class of failure and its text."""
    code, out = sh([*FRONT_END, "--no-skip-identical", "--single-unit", "--uhdm", "s.uhdm", "--top-module", "t", "t.sv"], folder, 60, memory=False)
    if code: return ("front end crashed" if code < 0 or code > 100 or "Unhandled" in out else "front end refused"), out


def velosim(folder, name="model", options=(), flags=("-O0",), settle="checked", outside_clock=False):
    """Builds and runs a model from s.uhdm. Returns "ok" or a class of failure, and the text."""
    sub = Path(folder) / name
    sub.mkdir(exist_ok=True)
    (sub / "Vt.h").unlink(missing_ok=True)   # the generator keeps an existing one
    code, out = sh([READER, "../s.uhdm", "Vt.h", "--settle-reads", "--no-assert-case", *([] if outside_clock else ["--self-driven"]), *options], sub, 60)
    if code: return ("generator crashed" if code < 0 or code > 100 else "generator refused"), out
    defines = CLOCKED if outside_clock else SELF_DRIVEN
    headers = [] if flags[0] != "-O0" else compiled_header("velosim", '#include "velosim_verilated.hpp"\n', [f"-I{RUNTIME}"])
    code, out = sh(["g++" if name == "gcc" else CXX, "-std=c++20", *flags, "-pthread", "-w", "-I.", f"-I{RUNTIME}", *headers, *defines, HOST, *imported(folder), "-fuse-ld=gold", "-o", "model"], sub, 300)
    if code: return "bad C++", out
    code, out = sh(["./model"], sub, RUN_SECONDS, VELOSIM_SETTLE=settle)
    if code: return ("model hangs" if code == -99 else "model crashed" if code < 0 else "model failed"), out[-3000:]
    return "ok", out


def verilator_runtime():
    """Verilator's runtime and headers, compiled once. Returns compiler arguments."""
    root = Path(sh([VERILATOR, "--getenv", "VERILATOR_ROOT"], WORK, 30)[1].strip()) / "include"
    flags = [*(f"-DVM_{x}=0" for x in ("COVERAGE", "SC", "TRACE", "TRACE_FST", "TRACE_VCD", "TRACE_SAIF")), "-DVM_TIMING=1", f"-I{root}", f"-I{root}/vltstd"]
    headers = compiled_header("verilator", '#include "verilated.h"\n#include "verilated_timing.h"\n', flags)
    folder = headers[1].parent
    objects = [folder / f"{x}.o" for x in ("verilated", "verilated_timing", "verilated_random", "verilated_threads", "verilated_dpi")]
    with lock, open(folder / "lock", "w") as file:
        fcntl.flock(file, fcntl.LOCK_EX)
        for o in objects:
            if o.exists(): continue
            code, out = sh([CXX, "-std=c++20", "-O0", "-pthread", "-w", *flags, "-c", root / f"{o.stem}.cpp", "-o", f"{o}.part"], folder, 300)
            if code: sys.exit(f"compiling Verilator's runtime failed:\n{out[-2000:]}")
            Path(f"{o}.part").rename(o)
    return [*flags, *headers, *objects]


def verilator(folder, *options):
    """Builds and runs t.sv with Verilator."""
    folder = Path(folder)
    shutil.rmtree(folder / "verilator", ignore_errors=True)
    code, out = sh([VERILATOR, "--cc", "--main", "--exe", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", "--no-assert-case", "--prefix", "Vt",
                    "--top-module", "t", "--Mdir", "verilator", "--x-assign", "0", "--x-initial", "0", *options, "t.sv"], folder, 60)
    if code: return "Verilator refused", out
    parts = sorted(p.name for p in (folder / "verilator").glob("*.cpp") if p.name != "Vt__ALL.cpp")
    (folder / "verilator/all.cpp").write_text("".join(f'#include "{p}"\n' for p in parts))
    code, out = sh([CXX, "-std=c++20", "-O0", "-pthread", "-w", *verilator_runtime(), "-I.", "all.cpp", *imported(folder), "-fuse-ld=gold", "-o", "model"], folder / "verilator", 300)
    if code: return "Verilator's C++ is bad", out
    code, out = sh(["verilator/model"], folder, RUN_SECONDS)
    # Verilator 5.050 gets some constant functions wrong, so the lines about them count only for VeloSim.
    return ("ok" if code == 0 else "Verilator's model failed"), "\n".join(l for l in out.splitlines() if not l.startswith(("- ", "CONST")))


def icarus(folder):
    """Builds and runs t.sv with Icarus, which reads only designs of generator --plain and small examples."""
    if imported(folder): return "Icarus has no C functions", ""
    code, out = sh(["iverilog", "-g2012", "-s", "t", "-o", "icarus.vvp", "t.sv"], folder, 60)
    if code: return "Icarus can't read it", out
    code, out = sh(["vvp", "-n", "icarus.vvp"], folder, 60)
    return "Icarus failed" if code else "ok", "\n".join(l for l in out.splitlines() if not l.startswith(("CONST", "WARNING:", "         ")) and "$finish called at" not in l)


def lines(text):
    """The lines to compare. Those with RP come from blocks that may run in any order at the same time."""
    all = [l.rstrip() for l in text.strip().splitlines()]
    return [l for l in all if "RP" not in l] + sorted(l for l in all if "RP" in l)


def first_difference(x, y):
    """Where text x differs from text y first, or "" if it doesn't."""
    x, y = lines(x), lines(y)
    for i, (p, q) in enumerate(zip(x, y)):
        if p != q:
            fields = [k for k, (m, n) in enumerate(zip(p.split(), q.split())) if m != n]
            return f"line {i} fields {fields[:8]}: " + "; ".join(f"{p.split()[k]} for {q.split()[k]}" for k in fields[:2])[:200]
    return f"{len(x)} lines for {len(y)}" if len(x) != len(y) else ""


def brief(text):
    ls = [l for l in str(text).splitlines() if re.search(r"rror|UNSUPP|unres|line|signal", l) and "classes=" not in l] or str(text).splitlines()[-2:]
    return " / ".join(ls[:2])[:230]
