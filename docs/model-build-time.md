# Build time of a model

The generator writes a model as one C++ header, `Vt.h` or `V<top>.h`. `velosim_build` compiles it in parts:

1. It moves the bodies of large functions out of the class, into several files. Small functions stay in the header, so
   the compiler can still inline them everywhere.
2. It precompiles the runtime (`velosim_verilated.hpp`) once. All models with the same runtime, compiler and C++ options
   share the result.
3. It compiles the parts at the same time, and links them.

`velosim_cc --exe --build` and `--binary`, the adapter in `tools/M10Qualification` and `tools/SpeedBench` do this by
themselves. Scripts that call Clang can put it before their command:

```sh
velosim_build --model obj/Vt.h -- clang++-19 -std=c++26 -O3 -Iobj -Inative/compiler host.cpp -o model
```

## Compilers

Models and their runtime are C++26 since December 27, 2026, so a program that includes a model needs `-std=c++26` (`/std:c++latest` with `cl`).
`velosim_cc`, the test adapter and the speed run set it by themselves.

| Compiler | Version to use | What was checked |
|---|---|---|
| Clang on Linux | 19 or newer | 19: all tests. 18 and 20: PicoRV32 builds and gives the same output |
| GCC | 14 or newer; 13 doesn't have `-std=c++26` | 14.2: PicoRV32 builds and gives the same output |
| Clang on Windows, x86-64 and ARM | 19 or newer | compiled only, with Clang and MinGW libraries from Zig 0.17.1 |
| Clang on a Mac | Apple's Clang of Xcode 16.3 or newer, or LLVM 19 | compiled only, with Clang and libc++ from Zig 0.17.1 |

Models contain a small part of RailwayForge (`velosim_railway.hpp`), changed in two places so that Clang 18 and GCC 14 take it; RailwayForge's own headers need Clang 19.

The change made no simulation faster or slower: for 15 benchmark designs, Clang 19 makes the same instructions from C++20 and C++26. Reading the runtime takes 0.4 to
1.5 s longer, because C++26 makes the standard headers larger. A divided build does that once for all models.

## One file, for profiling

The generator's output is always the single header, and changes made to it by hand are picked up by the next build. To
compile it as one file too, use any of these:

- `velosim_cc --single-file`
- `velosim_build --single-file`
- `VELOSIM_SINGLE_FILE=1` in the environment, for everything, including the adapter and the speed run

Profiles of a divided build show the lines of the single header as well, because the parts point back to it.

## Settings

| Setting | Meaning |
|---|---|
| `-j N`, `VELOSIM_JOBS` | Compilers to run at once. Default: one per processor |
| `--times`, `VELOSIM_BUILD_TIMES=1` | Print the time of each step |
| `VELOSIM_CACHE_SIZE` | Limit for reused objects and generated models, for example `500M` or `20G`. Default `5G`. Those unused for longest go first. `0`: none are used or kept |
| `VELOSIM_CACHE` | Folder for the compiled runtime and the reused objects. Default `~/.cache/velosim`, on Windows `%LOCALAPPDATA%\velosim\cache`. Runtimes unused for two weeks are removed. The folder can be deleted at any time |

The parts are kept in `<model>.pieces` beside the model, with the messages of the compiler. A part that didn't change is
not compiled again.

## Reusing objects of other builds

Compiled parts, the host program and the design's own C++ files are also kept in `objects` in the cache folder. All builds of a user share them,
so a model that was built before is only linked, also in a new folder or a fresh checkout. After a change in the design, only the parts whose
code changed are compiled. `--times` tells how many objects came from the cache.

An object is reused only if everything it was made from is the same. Its key is a SHA-256 digest of:

- its own code and the class of the model, or the whole preprocessed text for other C++ files
- all headers it can see, preprocessed: the runtime, the system's, and those that an include folder or `-include` brings
- the C++ options, the processor that `-march=native` stands for, and version, size and time of the compiler's program file

Line numbers and folders count only if they can end up in the object: with `-g`, sanitizers, coverage, or code that uses `__LINE__` and the like.
With options that read or write other files, such as profiles and plugins, and for sources that give warnings, everything is compiled each time.
Entries are checked when they are read, and a damaged one is compiled again. Builds can run side by side.

| Change in VeeR EH1 | Parts compiled, of 13 | Seconds |
|---|---|---|
| None, in a new folder | 0 | 0.9 |
| A comment | 1 | 2.5 |
| An expression in the ALU | 2 | 2.4 |
| The text of a `$display` that stays in the class | 13 | 5.3 |
| A new register | 13 | 6.0 |
| Everything new | 13 | 5.3 |

(2026-12-28, 4 processors in the cloud, Clang 19, `-O3`, C++ only.) A new signal changes the numbers in the names of the others and the layout of the class, so
nearly everything is compiled again.

Not reused: the elaborated design, and models that are compiled as one file or with another compiler than Clang.
`VELOSIM_CACHE_SIZE=0` switches it off, and the reuse of generated models too. The tests, the test adapter and the speed run do that, because they have to compile for real.

## Reusing the generated C++

`velosim_csharp_uhdm` keeps the C++ of designs whose `.uhdm` file has at least 2 MB, in the same folder and under the same limit. If nothing changed, it writes that
file again and repeats its messages. For XuanTie C910 that takes 2.6 s instead of 78, and a model takes up 150 MB of the cache.

The key is a digest of the whole design file, all options in their order, the content of the files they name (`--groups`, `--metacomments`, `--vpi-rules`), and the generator's
own program file. Nothing is kept if one of them changes while the generator runs. With options that write further files or read the sources of the design (`--coverage-*`,
`--systemc`, `--stats`, `--make-json`, `--dpi-hdr`, `--split-initial`, `--no-inline`, `--gpu-*`), it always generates. `velosim_cc` does so too.

It needs Clang. With another compiler, or if a part can't be compiled, `velosim_build` says so and runs the original
command.

Two things differ from the original command. The constructor of a very large model isn't optimized, because it runs once.
And two internal LLVM settings limit work that takes long on large generated functions. Each one is tried out once per
compiler and left out if the compiler doesn't know it.

## Measurements

2026-12-24, 4 processors in the cloud, Clang 19 with `-O3 -fvectorize -fslp-vectorize`, from source to program, in
seconds. Verilator 5.050 ran `make -j4`. Timings there vary by about 20%.

| Design | One file | Divided | Verilator |
|---|---|---|---|
| XuanTie E902 | 60 | 16 | 18 |
| VeeR EH1 | 57 | 23 | 25 |
| PicoRV32 | 11 | 3.3 | 9.8 |
| FFT-stream | 10 | 2.8 | 8.4 |
| VeeR EH2 | not measured | 68 | 65 |

One function of VeeR EH2 takes 40 of its seconds. It fills a 4,192-bit vector piece by piece with `put_u64`, which
copies the whole vector each time.

Native Windows with Clang 23, on a PC that was busy with other work, C++ compile only: PicoRV32 23 s as one file and 8 s
divided, XuanTie E902 64 s and 29 s.

The first build with new C++ options also compiles the runtime, which takes about 10 seconds more on 4 processors.

The divided model runs as fast: instructions per clock cycle are the same on all nine designs of `tools/SpeedBench`,
within 0.1%.

With waveforms (`--trace`), VeeR EL2 compiles in 35 seconds. It took 161 while one function registered all 76,000 names.
The generator now writes several functions for them, and also for the calls of a clock when a design has more than 5,000
separate processes.

## UVM

A model with a class library is divided differently: all functions of its classes move, and neighbors stay in one part,
because every part compiles the templates of the classes that it uses. That takes about twice the work of one file, so
with fewer than three jobs the model stays in one file. The UVM checks in `tools/M10Qualification` run several at a time
and divide only if three processors are free for each.

`uvm/agent.sv` with UVM 2017 and 4 processors: 45 seconds instead of 63 without optimization, about 150 instead of 287
with `-O2`. Verilator writes 1,740 files for it, and compiling them with 4 jobs and `-O0` wasn't done after 500 seconds.

## Deeply nested code

The code generator runs on a thread with a stack of up to 512 MB, of which only the used part takes memory. It handles the deepest nesting that
the front end accepts, whatever stack the program itself has. The front end reports deeper code as an error.

Clang stops at 256 nested brackets by default. `velosim_cc` and `velosim_build` raise that limit (`-fbracket-depth`), and on Linux and macOS
they also raise the stack limit for the compiler. Where the stack can't grow, as on Windows, the bracket limit is 744 and Clang reports deeper
code as an error. A build that calls `clang++` directly needs `-fbracket-depth=<n>` for models with more than 256 levels.
