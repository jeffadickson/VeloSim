"""Verilator v5.050 drivers that build their design with Verilator's own makefiles or CMake package.

VeloSim has neither, so those commands can neither pass nor fail and are left out. The design is built and run
in the adapter's own way instead, and every check that the driver makes of the run still applies.
"""
import os
from pathlib import Path
import shlex

# Tests generate and compile for real: results of earlier builds aren't used, unless VELOSIM_CACHE_SIZE says so.
os.environ.setdefault("VELOSIM_CACHE_SIZE", "0")


def front_end():
    """The program that starts the C# front end, and its first arguments: vfe-cs itself, or .NET with vfe-cs.dll."""
    cli = os.environ["VELOSIM_CSHARP_CLI"]
    if cli.endswith(".dll"):
        return os.environ.get("VELOSIM_CSHARP_DOTNET", "dotnet"), [cli]
    return str(Path(cli).resolve()), []


def divided(model):
    """The words before a Clang command that build the model in several parts, with the runtime compiled ahead.

    VELOSIM_SINGLE_FILE=1 keeps the model in one file. Without the tool beside the reader there are no words.
    """
    reader = os.environ.get("VELOSIM_CSHARP_READER")
    tool = Path(reader).with_name("velosim_build") if reader else None
    return [str(tool), "--model", str(model), "--"] if tool and tool.is_file() else []


def leave_out(test, command):
    """Take the place of one build or run command of the driver. False if the command is something else."""
    build = BUILDS.get(test.name)
    if build is None or test.phase != "driver":
        return False
    text = " ".join(map(str, command))
    if not build.matches(test, text):
        return False
    if not test.verilator_internals:
        build.prepare(test)
    test.verilator_internals.append("not run: " + text[:200])
    return True


class HierarchyWithCmake:
    """t_hier_block_cmake: the sources and the C macro are those of t_hier_block_cmake/CMakeLists.txt."""

    @staticmethod
    def matches(test, text):
        return text.startswith(f'cd "{test.obj_dir}" && ')

    @staticmethod
    def prepare(test):
        # The design has C++ of its own, which velosim_vpi.py carries into the model.
        test.compile(v_flags2=["t/t_hier_block.cpp"], verilator_flags2=["--vpi"], make_flags=["CPPFLAGS_ADD=-DCPP_MACRO=cplusplus"])
        test.execute(logfile=test.obj_dir + "/run.log")


class EmbeddedModel:
    """t_embed1: a C++ function of the design owns a second model, made from t_embed1_child.v."""

    @staticmethod
    def matches(test, text):
        return test.obj_dir + "_child" in text

    @staticmethod
    def prepare(test):
        child = Path(test.obj_dir + "_child", "model")
        child.mkdir()
        graph = child / "source.uhdm"
        host, program = front_end()
        test.step("elaborate", 300, [host, *(test.managed(host, path) for path in program), "--no-skip-identical", "--uhdm",
                                     test.managed(host, graph), f"t/{test.name}_child.v"], str(child / "elaborate.log"))
        test.step("generate", 300, [os.environ["VELOSIM_CSHARP_READER"], str(graph), str(child / "Vt.h"), "--settle-reads"],
                  str(child / "generate.log"))
        # The C++ source includes ../t_embed1_child/Vt_embed1_child.h, seen from the model's folder. Both models are
        # called Vt, so this one is renamed.
        wrapper = Path(test.obj_dir, test.name + "_child", f"V{test.name}_child.h")
        wrapper.parent.mkdir()
        wrapper.write_text(f'#pragma once\n#define Vt V{test.name}_child\n#include "{(child / "Vt.h").resolve()}"\n#undef Vt\n',
                           encoding="utf-8")


BUILDS = {"t_embed1": EmbeddedModel, "t_hier_block_cmake": HierarchyWithCmake}


def without_archives(test, groups):
    """The source list of a compile call without the archive that a left-out command would have made."""
    if test.name not in BUILDS:
        return groups
    return [shlex.quote(word) for group in groups for word in shlex.split(group) if not word.endswith("__ALL.a")]
