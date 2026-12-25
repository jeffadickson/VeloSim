# CPU instructions for simulation models

Models can be built for any CPU of the same kind, or for the instructions of one CPU.

| Setting | Meaning |
|---|---|
| `portable` | Baseline instructions (SSE2 on x86-64, NEON on ARM). The program runs on other computers. |
| `native` | Everything the building computer has. The program may not start elsewhere. |
| a name, such as `x86-64-v3` or `apple-m1` | Passed to the C++ compiler as `-march=`, or on ARM as `-mcpu=` unless it starts with `armv`. |

- `velosim_cc --build` and `--binary` take `--cpu <setting>`, or read `VELOSIM_CPU` when the option is absent. The default is `native`, as before.
- The qualification adapters read `VELOSIM_CPU`. Their default is `portable`, as before.
- Clang takes the same values on Linux and native Windows. Only Linux has been tested. With `cl`, `native` still means `/arch:AVX2`, and only the `x86-64`, `x86-64-v2`, `x86-64-v3` and `x86-64-v4` names are known.
- `-CFLAGS` comes later on the command line, so a `-march` there wins.

## Is `native` faster?

Barely, on the designs measured (December 24, 2026). A cloud Xeon at 2.1 GHz with AVX-512, Clang 19, `-O3 -fvectorize -fslp-vectorize`, two-state models, one thread, runs
interleaved. Each figure is the median speed relative to the portable build of the same simulator. The machine is shared and single
runs vary by about 20%, so only larger differences mean something.

| Design | VeloSim x86-64-v3 | VeloSim native | Verilator x86-64-v3 | Verilator native |
|---|---|---|---|---|
| PicoRV32, Dhrystone | 1.01 | 0.85 | 0.99 | 1.02 |
| SERV, CoreMark | 1.03 | 1.04 | 0.99 | 1.00 |
| 64-tap FIR filter and 512-bit logic | 0.98 | 0.97 | 1.17 | 1.16 |
| VeeR EH1, CoreMark | 1.06 and 1.09 | 1.01 and 1.07 | 1.03 | 1.07 |
| XuanTie E902, CoreMark | 1.00 | 1.01 | 0.99 | 1.01 |

VeeR EH1 has two VeloSim runs. For each simulator, the program output was the same for every setting.

Before models recalculated only what a change reaches, VeeR EH1 ran at 0.77 with either setting. The AVX2 code for registers of 65 to 191
bits was the main cause, because it read whole blocks right after they had been written word by word, which stalls the processor.

## Wide vectors

Vectors of more than 64 bits are `Wide` in a generated model. It is written in C++ without instructions of one processor, so the
same model serves x86-64 and ARM. What decides its speed is a form that the compiler recognizes:

- Clang turns copies, AND, OR, XOR and choices of up to 16 words into vector instructions by itself, SSE2 in a portable build.
  Written by hand with SSE2, 128-bit logic was no faster, and a choice between two values was twice as slow.
- Longer logic, and every comparison from four words on, uses blocks of four words (Clang's vector types).
- Add and subtract use the compiler's carry functions, and their loops are unrolled, so they become one chain of add-with-carry.
- A shift of up to eight words by a variable amount has no branches. A constant amount and longer vectors take the direct loop.

On whole designs (December 25, 2026, one thread, median of 15 to 21 paired runs, speed relative to the previous code):

| Design | portable | x86-64-v3 |
|---|---|---|
| ModExp, 1,024-bit adders | 1.11 | 1.07 |
| CVFPU | 1.01 | 1.12 |
| Ibex | not measured | 1.08 |
| AES, ChaCha20, VeeR EH1 | 0.96 to 1.02 | 0.97 to 1.00 |

Two copies of the same program differ by up to 4% in this comparison.

Larger gains need loops that the compiler can vectorize in the first place, which the next section describes.

## Loops over arrays

`native/compiler/cpp_codegen_loops.inc` gives array code a form that Clang can vectorize, with any CPU setting:

- A `for` loop that declares its counter and has constant bounds becomes a plain C++ loop with a local counter. Its body may hold assignments,
  to fields of structures too, `if`, `case` and further loops. Function calls, `break` and delays keep the general form, and so does a model with VPI, tracing or coverage.
- An array element whose index can't leave the array is read and written without a bounds check.
- `sum += value` as the only statement of a loop adds up in a local variable and is cut to its width once.
- An array that a clock rewrites largely, such as a delay line, gets a second array for its nonblocking assignments. The commit copies the range
  that was written. Memories with a write or two per clock keep the queue of updates.

## std::simd

Not used in the generated models. Clang 19 with libstdc++ 13 has only `<experimental/simd>`. libc++ lists `std::simd` without a status, and
libstdc++ gained `<simd>` in GCC 16. The release notes of Visual Studio's build tools 14.52 don't mention it, so expect Clang on Windows, which uses the
Microsoft library, to lack it. `native/rtl/runtime.h` uses it when present. In the model code the place it could serve is the `Wide` type in `cpp_codegen.cpp`.
