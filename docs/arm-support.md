# Apple silicon and Windows on ARM

VeloSim and the models it generates are meant to build with Clang on x86-64 and on 64-bit ARM: Linux, macOS (Apple silicon) and Windows.

## Rules for processor-specific code

- Generated code contains no processor-specific instructions of its own. It calls small functions of the runtime.
- Inside those functions, prefer plain C++, `unsigned __int128` and the vectors of `velosim_simd.hpp`, which has the names of `std::simd`. No library
  has `std::simd` for ARM yet, so there the header's own version is used. One source
  then becomes SSE2, AVX2 or NEON. Clang turns `lo >> s | hi << 1 << (63 - s)` into `shrd` on x86-64. ARM has a double-width shift
  (`extr`) for fixed amounts only; for others Clang emits five simple instructions.
- Use intrinsics only where a measurement shows a gain, with a plain version below. `tests/native/processor_tests.cpp` compares each of
  them with a plain loop.
- Test for `__SIZEOF_INT128__`, not `_MSC_VER`: Clang for Windows defines both, and `_umul128` exists on x64 only.
- The order of memory accesses is looser on ARM. Data that another thread reads must be published with a release store and read after an
  acquire load, as `velosim_threads.hpp` does.
- Apple's C++ library is libc++. It has no complete `<experimental/simd>`, and a missing `#include` that libstdc++ forgives fails there.
  Before version 20 it also lacks `std::from_chars` for real numbers, and `std::jthread` by default.

## Differences that were found

- ARM can multiply and add in one instruction, which rounds once instead of twice, and Clang uses it by default. `real` arithmetic then gave other
  results than on x86-64. The runtime turns that off (`#pragma STDC FP_CONTRACT OFF`), also for `--cpu native` on x86-64.
- `yield` does nothing on most ARM processors, so waiting threads gave up their processor much too soon. They use `isb` instead.
- `--cpu` names a processor with `-mcpu=` on ARM, for example `--cpu apple-m1`. Names that start with `armv` go to `-march=`.

## What has been checked

There was no ARM hardware for this (December 24, 2026).

| | Linux on ARM | macOS on Apple silicon | Windows on ARM |
|---|---|---|---|
| Native programs and tests compile | yes, Clang 19 | yes, Clang and libc++ from Zig 0.17.1 | yes, same Clang with MinGW libraries; the main files also with Clang 23 and Microsoft's library |
| Tests run | yes, under QEMU 8.2 | no | no |

- Linux on ARM, emulated: all 71 CTest tests, with models built for `apple-m1`; the 614 tests of the C# front end on .NET 11 for ARM64; the 447 probes of
  `compiler_csharp_packed`, with the graphs written on x86-64; and the short checks of nine benchmark designs (VeeR EH1, XuanTie E902,
  PicoRV32, CVFPU, AES, ChaCha20, ModExp, AXI crossbar, 64-point FFT), whose output was the same as on x86-64.
- libc++ 19 on x86-64 Linux, as a stand-in for the C++ library of macOS: all 71 CTest tests, with models that use it too.

## Still needs real hardware

- Running anything on macOS or Windows on ARM, including the crash guard of co-simulation plugins, which changes the stack pointer of a
  Windows ARM thread.
- Building with Apple's own Clang, and linking with Microsoft's C++ library for ARM (`tools/build-windows.ps1` picks the ARM tools there).
- Threads: an emulator on an x86-64 machine doesn't reorder memory accesses as an ARM processor does, so passing there proves little.
- All speeds.

## Testing on real ARM machines

The workflow `.github/workflows/arm.yml` ("ARM hardware") builds everything and runs the quick tests on GitHub's Apple silicon and Windows ARM machines.
It starts only by hand: on GitHub under Actions, "ARM hardware", "Run workflow". The machines are free for public repositories.

## Testing on emulated ARM

On an x86-64 Linux machine with `clang-19`, `lld-19`, `g++-aarch64-linux-gnu` and `qemu-user-static`, and QEMU registered with binfmt_misc:

```sh
cmake -G Ninja -S . -B build-arm -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_C_COMPILER=clang-19 -DCMAKE_CXX_COMPILER=clang++-19 \
  -DCMAKE_C_COMPILER_TARGET=aarch64-linux-gnu -DCMAKE_CXX_COMPILER_TARGET=aarch64-linux-gnu \
  -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld-19 -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld-19 -DCMAKE_MODULE_LINKER_FLAGS=-fuse-ld=lld-19 \
  -DVELOSIM_BUILD_COMPILER=ON -DVELOSIM_VFE_CPP_DIR=../velosim-frontend/cpp -DVFE_ENABLE_NATIVE_SIMD=OFF
ninja -C build-arm
QEMU_LD_PREFIX=/usr/aarch64-linux-gnu VELOSIM_CXX=<wrapper>/clang++ ctest --test-dir build-arm -j4
```

The wrapper must be called `clang++` and add `--target=aarch64-linux-gnu -fuse-ld=lld-19`. A cross compiler can't tell which processor `native` means, so
it also has to replace `-mcpu=native`, for example with `-mcpu=apple-m1`. The C# front end runs under QEMU with `DOTNET_TieredCompilation=0`; without it,
.NET 11 crashed there at the end of most runs.
