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

- A loop that calculates (`sum += a[i] * b[i]`, or `state[i] <= state[i+1] + x * c[i]`) is written with vector types, eight elements at a time, or
  sixteen for bytes. See the next section. Loops that only move elements, or use operators without such a form, stay plain loops.

## std::simd

Generated models use the names and meaning of C++26's `std::simd` for vectors, through `native/compiler/velosim_simd.hpp`: comparing registers for changes, `Wide`
values, and loops over arrays (`Lanes` and what follows it in `cpp_codegen_loops.inc`). `vsim_simd` is `std::simd` itself where the library has it. Elsewhere the header
defines the few parts that models need, with the vector types of Clang and GCC, or plain arrays.

As of December 27, 2026 the library has it only in GCC 16 on x86-64 (libstdc++'s `<simd>` needs SSE2 and C++26's expansion statements):

| | std::simd |
|---|---|
| GCC 16.2, x86-64, also MSYS2 on Windows | yes |
| GCC 16.2, ARM | no |
| Clang 19 and 23 with libstdc++ 16 | no, they lack expansion statements |
| Clang with libc++ (Apple) | no |
| Clang or cl with Microsoft's library | no |

`VELOSIM_OWN_SIMD` selects our version with GCC 16 too. The probe `vectorloops` gives the same checksum as Verilator with either, with Clang 19 and 23, GCC 13 and 16, AVX2,
and on emulated ARM. `products` multiplies 16-bit factors in lanes of 64 bits from SSE4.1 on, because `vpmuldq` is faster than `vpmulld`.

Speed against the code before (medians of 21 to 25 paired runs, one thread, Clang 19):

| Design | portable | x86-64-v3 |
|---|---|---|
| FIR-direct | 1.17 | 1.00 |
| FIR-bank | 1.05 | 1.07 |
| FFT-parallel (from the loop hint below) | 1.28 | 1.31 |
| 21 other designs | 0.98 to 1.02 | not measured |

Two copies of one program differ by up to 2.5% here. Sixteen lanes of 32 bits were slower than eight. GCC 16 isn't the better compiler for models: on ten designs it ran
at 0.53 (ChaCha20) to 1.31 (SHA256) of Clang 19's speed, at 0.80 for VeeR EH1. Clang 23 was at 0.98 to 1.07.

A text pass that looks for stores (`stores_array`) has to know `unchecked_load<...>(array.data() + ...)` as a load. It didn't at first, the delay lines went back to queues, and
FIR-bank took 16 times as long.

## Loop hints

Measured again on December 27, 2026 on the 24 usual designs. 12 of them have loops of the design left in the model, and so has OpenTitan (402). C910 and XiangShan have none.

- No hint, `unroll(full)` everywhere, and `vectorize(enable) interleave(enable)` give the same program for CVFPU, Ethernet10G, FIR-bank, Ibex, NoC-8x8 and biRISC-V.
- `vectorize(enable)` was never faster. It ran FIR-direct at 0.63 of the speed: Clang vectorizes the loop by itself, and in a better way.
- `unroll(full)` on all loops: FIR-direct 1.03, all others equal within the noise.
- The hint that models had was for any loop over parts of vectors with up to 64 turns. It cost FFT-parallel a quarter of its speed: two loops, a checksum and a random number,
  that select bits at fixed places. Limiting it to 16 turns helped there and Caliptra (1.04), but made OpenTitan 3% to 4% slower. Now it is for loops that select bits at a
  place which depends on the counter, where unrolling removes range checks, masks and shifts. `Wide` keeps its hints.

The largest designs with this and the vector types, against the code before (same output, medians of 5 to 15 runs in turns): C910 1.02 and XiangShan 1.00 (measured with the limit
of 16 turns, but neither has such loops), OpenTitan 1.01 to 1.02, Caliptra 1.01. A second copy of the same program gave 0.98 to 1.02.

## Other parts of C++26

What could serve the generated code, besides `std::simd`. Checked with Clang 19 and 23 and GCC 16.

| Feature | Use | State |
|---|---|---|
| `#embed` | The tool could embed its runtime headers without CMake's conversion | Clang 19, GCC 15 |
| `static_assert` with a computed message, `= delete("reason")` | Clearer errors when a model meets the wrong runtime | Clang 19 |
| `_` as a name that isn't used, pack indexing | Shorter generated and runtime code | Clang 19, GCC 14 and 15 |
| Loops without end are defined (P2809) | A design's `forever` can't be removed by the compiler | Clang 19, GCC 14 |
| Uninitialized locals are "erroneous", no longer undefined (P2795) | Safer, but GCC 16 fills local arrays with zeros under `-std=c++26`. No cost on ChaCha20 and FIR-bank. `[[indeterminate]]` stops it for an array that is written first; Clang 23 ignores that with a warning | GCC 16 |
| `std::inplace_vector` | Update queues with a fixed limit, without heap memory | libstdc++ 16 only |
| `std::function_ref` | Callbacks of the runtime without a copy or heap memory | libstdc++ 16 only for now |
| Contracts, reflection | Reflection could list signals for VPI and saved states. The generator already writes those lists | not in Clang |

Saturating arithmetic, `std::hive` and `std::execution` solve nothing that models have.
