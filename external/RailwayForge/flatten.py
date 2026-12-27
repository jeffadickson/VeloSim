#!/usr/bin/env python3
"""Writes native/compiler/velosim_railway.hpp, the Result type of RailwayForge as one file, because the runtime of a model is
copied file by file. Usage: flatten.py <RailwayForge checkout>. Nothing is changed but what the file's head says."""
from pathlib import Path
import re
import subprocess
import sys

source = Path(sys.argv[1])
commit = subprocess.run(["git", "-C", source, "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()
includes, parts = set(), []
for name in ("contextual_error.hpp", "unit.hpp", "result.hpp"):
    text = (source / "ports/cpp26/include/railwayforge" / name).read_text(encoding="utf-8")
    includes |= set(re.findall(r"^#include (<\w+>)$", text, re.M))
    text = re.sub(r"^#(pragma once|include .*)\n", "", text, flags=re.M)
    # Clang 18, which Ubuntu 24.04 calls clang++, finds no std::expected in GCC's library.
    text, found = re.subn(r"(?ms)^(    \[\[nodiscard\]\][^\n]*(?:from|to)_expected\(.*?^    }\n)", r"#ifdef __cpp_lib_expected\n\1#endif\n", text)
    if name == "result.hpp" and found != 2:
        sys.exit("result.hpp has another form than expected")
    parts.append(re.sub(r"= delete\((\".*?\")\);", r"= VSIM_DELETED(\1);", text).strip("\n"))
head = f"""#pragma once
// Result<T, E> of RailwayForge: https://github.com/jeffadickson/RailwayForge, ports/cpp26, commit {commit[:7]}, MIT License,
// Copyright (c) 2026 Jeff Dickson. Written by external/RailwayForge/flatten.py. Don't change it here.
// It is the same code as one file, in a namespace of its own, because the program around a model may use another version.
// A deleted function gives its reason, and std::expected is there, only with compilers that know them.
#ifndef VSIM_RAILWAY
#define VSIM_RAILWAY
""" + "".join(f"#include {i}\n" for i in sorted(includes)) + """
#if defined(__cpp_deleted_function)
#define VSIM_DELETED(reason) delete(reason)
#else
#define VSIM_DELETED(reason) delete
#endif
#define railwayforge vsim_railway

"""
target = Path(__file__).resolve().parents[2] / "native/compiler/velosim_railway.hpp"
target.write_text(head + "\n\n".join(parts) + "\n\n#undef railwayforge\n#undef VSIM_DELETED\n#endif\n", encoding="utf-8", newline="\n")
