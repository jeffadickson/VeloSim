// velosim_build: runs the C++ compiler for a generated model, with the model divided into files that compile at once.
#include "model_build.hpp"

#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
    velosim::compiler::BuildOptions options;
    int i = 1;
    for (; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--single-file") options.single_file = true;
        else if (a == "--times") options.times = true;
        else if (a == "--model" && i + 1 < argc) options.model = argv[++i];
        else if (a == "-j" && i + 1 < argc) options.jobs = static_cast<unsigned>(std::strtoul(argv[++i], nullptr, 10));
        else if (a == "--") { ++i; break; }
        else { i = argc; break; }
    }
    if (i >= argc || options.model.empty()) {
        std::cerr << "Usage: velosim_build --model <model.h> [options] -- <clang++ command that builds the program>\n"
                     "  --single-file   Run the command as it is, with the model in one file (for profiling).\n"
                     "                  VELOSIM_SINGLE_FILE=1 does the same\n"
                     "  -j <n>          Compilers to run at once (default VELOSIM_JOBS, or all processors)\n"
                     "  --times         Report the time of every step\n"
                     "The compiled runtime is kept in VELOSIM_CACHE (default ~/.cache/velosim, on Windows\n"
                     "%LOCALAPPDATA%\\velosim\\cache).\n";
        return 2;
    }
    return velosim::compiler::build_model({argv + i, argv + argc}, options);
}
