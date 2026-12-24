# CPU instructions for simulation models

Models can be built for any CPU of the same kind, or for the instructions of one CPU.

| Setting | Meaning |
|---|---|
| `portable` | Baseline instructions (SSE2 on x86-64). The program runs on other computers. |
| `native` | Everything the building computer has. The program may not start elsewhere. |
| a name, such as `x86-64-v3` | Passed to the C++ compiler as `-march=`. |

- `velosim_cc --build` and `--binary` take `--cpu <setting>`, or read `VELOSIM_CPU` when the option is absent. The default is `native`, as before.
- The qualification adapters read `VELOSIM_CPU`. Their default is `portable`, as before.
- Clang takes the same values on Linux and native Windows. Only Linux has been tested. With `cl`, `native` still means `/arch:AVX2`, and only the `x86-64`, `x86-64-v2`, `x86-64-v3` and `x86-64-v4` names are known.
- `-CFLAGS` comes later on the command line, so a `-march` there wins.

## Is `native` faster?

Not on the designs measured so far (December 24, 2026). A cloud Xeon at 2.1 GHz with AVX-512, Clang 19, `-O3 -fvectorize -fslp-vectorize`, two-state models, one thread, runs
interleaved. Each figure is the median speed relative to the portable build of the same simulator. The machine is shared and single
runs vary by about 20%, so only larger differences mean something.

| Design | VeloSim x86-64-v3 | VeloSim native | Verilator x86-64-v3 | Verilator native |
|---|---|---|---|---|
| PicoRV32, Dhrystone | 0.96 | 0.92 | 0.99 | 1.02 |
| SERV, CoreMark | 1.12 | 1.19 | 0.99 | 1.00 |
| 64-tap FIR filter and 512-bit logic | 1.02 | 0.79 | 1.17 | 1.16 |
| VeeR EH1, first 120 cycles of CoreMark | 0.77 | 0.76 | 1.03 | 1.07 |
| XuanTie E902, first 100 cycles of CoreMark | 0.90 | 0.94 | 0.99 | 1.01 |

Verilator ran the first 60,000 cycles of the two larger cores. For each simulator, the program output was the same for every setting.

SERV's gain did not repeat: an earlier run gave 0.93 and 1.04. The clear differences are losses: VeeR EH1 with either setting, and the wide design with `native`. With the AVX2 code of the generated `Wide`
type switched off, VeeR EH1 with `x86-64-v3` ran at 0.90 to 0.99 of the portable speed in two runs. Most time goes to scalar combinational logic
(`eval_comb0` takes 84% of the instructions on SERV), which wider vectors don't help.

## std::simd

Not used in the generated models. Clang 19 with libstdc++ 13 has only `<experimental/simd>`. libc++ lists `std::simd` without a status, and
libstdc++ gained `<simd>` in GCC 16. The release notes of Visual Studio's build tools 14.52 don't mention it, so expect Clang on Windows, which uses the
Microsoft library, to lack it. `native/rtl/runtime.h` uses it when present. In the model code the place it could serve is the `Wide` type in `cpp_codegen.cpp`.
