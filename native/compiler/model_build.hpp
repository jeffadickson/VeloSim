// Compiles a generated model as several files at once, with the runtime precompiled. See docs/model-build-time.md.
#pragma once

#include <string>
#include <vector>

namespace velosim::compiler {

struct BuildOptions {
    /// The generated header. The host includes it by this file name.
    std::string model;
    /// Leave the model in one file, for profiling and for changes by hand. VELOSIM_SINGLE_FILE=1 does the same.
    bool single_file = false;
    /// Compilers to run at once. 0: VELOSIM_JOBS, or else the number of processors.
    unsigned jobs = 0;
    /// Report the steps and their times on stderr. VELOSIM_BUILD_TIMES=1 does the same.
    bool times = false;
};

/// Does what `command` does: a complete clang++ call that compiles and links the model, for example
/// `clang++ -std=c++20 -O3 -Iobj host.cpp -o model`. Runs the command itself if the model can't be divided,
/// if the compiler isn't Clang, or if any part of the divided build fails. Returns the exit status.
int build_model(const std::vector<std::string>& command, const BuildOptions& options);

} // namespace velosim::compiler
