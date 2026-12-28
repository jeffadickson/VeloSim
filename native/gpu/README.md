# VeloSim.Gpu — Vendor-Neutral WebGPU/WGSL Batch RTL Subproject

`native/gpu` is an opt-in subproject of VeloSim that lowers bounded `velosim.rtl.v1`
structural RTL designs into **Structure-of-Arrays (SoA) `u32`-limb** batch kernels
and portable **WGSL** compute shaders (`@compute @workgroup_size(64)`).

It is explicitly **not NVIDIA-specific**: the same emitted WGSL runs via
`wgpu-native` (or browser WebGPU) on **Vulkan** (Intel iGPU/Arc, AMD, NVIDIA on
Linux/Windows), **DirectX 12** (Windows), and **Metal** (macOS Apple Silicon).

## Architecture

- **`include/velosim_gpu/ir.hpp`, `src/ir.cpp`** — Bounded JSON parser and GPU-subset
  validator for `velosim.rtl.v1` (1..64-bit unsigned words, 2-state and 4-state,
  edge-driven synchronous `body`, continuous assigns, `if`/`else`, `nba`/`blocking`).
- **`include/velosim_gpu/soa_batch.hpp`, `src/soa_batch.cpp`** — Independent scalar
  oracle (`eval_scalar_cycles`) and `u32`-limb SoA CPU batch engine (`eval_soa_batch_cpu`)
  using the exact same `state_buf[slot * N + tid]` layout as the GPU shader, plus a
  built-in 64-bit maximal-length Rule 90/150 CA (`RULE_MASK = 64'h4797_B2C9_5720_7246`).
- **`include/velosim_gpu/wgsl_emitter.hpp`, `src/wgsl_emitter.cpp`** — Emits fused
  `K`-cycle WGSL compute shaders with optional on-GPU CA 90/150 stimulus generation.
- **`include/velosim_gpu/wgpu_runner.hpp`, `src/wgpu_runner.cpp`** — Optional
  `wgpu-native` (`webgpu.h`) host runner for native Vulkan/DX12/Metal dispatch.
- **`webgpu/index.html`** — Zero-install browser WebGPU runner for testing the
  64-bit maximal-length CA 90/150 kernel on Intel/AMD/NVIDIA/Apple GPUs immediately.

## Build & Test

As part of VeloSim (CPU oracle + WGSL emitter + parity tests, zero GPU SDK required):

```sh
cmake -S . -B build-gpu -G Ninja -DVELOSIM_BUILD_GPU=ON
cmake --build build-gpu --target velosim-gpu-emit velosim_gpu_tests
ctest --test-dir build-gpu -R gpu_batch --output-on-failure
```

With native `wgpu-native` GPU execution enabled (Vulkan / DX12 / Metal). This needs the
v22 C API (tested with v22.1.0.5); later releases changed `webgpu.h` incompatibly:

```sh
cmake -S . -B build-gpu -G Ninja \
  -DVELOSIM_BUILD_GPU=ON \
  -DVELOSIM_GPU_WITH_WGPU=ON \
  -DVELOSIM_WGPU_PREFIX=/path/to/wgpu-native
cmake --build build-gpu --target velosim-gpu-emit velosim_gpu_tests
./build-gpu/bin/velosim-gpu-emit --builtin ca90_150 --instances 65536 --cycles 1024 --verify-cpu --run-gpu
```

## Qualification Scope

- **Batch throughput target:** Designed for multi-instance / multi-stimulus workloads
  (fuzzing, seeded regressions, fault injection), not single-instance latency.
- **Current GPU subset v0:** Unsigned 1..64-bit signals (1–2 `u32` limbs), 2-state and
  4-state (`aval`/`bval`), `initialization`, one-clock synchronous `body`, continuous assigns,
  direct signal targets. Operator names and meanings are those of `velosim.rtl.v1`.
- **Rejected with an error:** memories, `combinational` blocks, signed arithmetic, multiply and
  divide, `case`, event processes, reading the clock as data, dynamic containers and DPI-C.
- **Batch size:** one run is limited to the default WebGPU limits, 128 MiB of state and
  65535 workgroups.
- **Oracle parity:** `gpu_batch` checks every operator against VeloSim's structural runtime
  (`native/rtl/runtime.h`), and checks the scalar oracle, the SoA engine and, when built with
  `wgpu-native` on a machine with an adapter, the GPU against each other bit for bit.

## Running generated models on the GPU (`model/`)

The subset above takes hardly any real design. `velosim-gpu-model` goes another way: it takes the C++ that VeloSim generates for the
processor, as LLVM IR, and translates it to one WGSL shader. All instances run side by side, each with random inputs from its own seed.

```sh
vfe-cs --single-unit --top-module dut --uhdm s.uhdm dut.sv
velosim_csharp_uhdm s.uhdm Vt.h --gpu-test test.cpp --gpu-fail fail
F="-std=c++26 -O2 -I native/compiler test.cpp"
clang++ $F -DVELOSIM_ON_GPU -fno-vectorize -fno-slp-vectorize -fno-unroll-loops -S -emit-llvm -o test.ll
velosim-gpu-model test.ll --instances 4096 --cycles 10000 --results gpu.txt
clang++ $F -o test && ./test 4096 10000 1 processor.txt      # the same on the processor
cmp gpu.txt processor.txt
```

`--gpu-test` writes a program that gives every input port a random value in each cycle. The first clock has a period of 20 time units, all
others half its speed. Clocks and resets are found by their usual names; otherwise name them with `--gpu-clock a,b` and `--gpu-reset ~a,b`
(`~`: active low). `--gpu-seed` names inputs that keep the seed, such as one that chooses a random program, and `--gpu-fail` outputs that report a
failure. `--gpu-count` names an output that counts checks, so that a test that never checked anything doesn't look good, and `--gpu-keep` one or two outputs whose last values are kept. Each line of the results has the seed, whether the simulation ended by itself, a hash of all outputs after every cycle in two numbers, the cycles, and the
first cycle after which a failure was reported, counted from 1, or 0, the last count of checks, and the two values of `--gpu-keep`. The model has no waveforms and only the plain version of its logic.

What to know before relying on it:

- **It is the same generated code**, so a difference between GPU and processor is a fault of the translation or of the driver, not of VeloSim. To
  find faults in VeloSim or in a design, the design has to check itself (`--gpu-fail`), or the seeds of interest are repeated in another simulator.
- **GPUs have no calls.** Drivers put every function in line, so a design with delays and waits (coroutines) is far too large: the tool says so and
  gives the size. `initial` blocks without delays are fine. Prints are left out.
- **No doubles.** `real`, and a few functions like them, stop an instance when it gets there; the results say so (exit code 1).
- An assertion or a `unique case` that fails ends an instance, as `$stop` does on the processor.
- Functions that call themselves are written twice (`--copies`), and memory from the heap is limited (`--heap`).
- **`--registers N`** keeps the N busiest words of an instance's memory in registers during a call. Four runs of 250 cycles in the interpreter find them. Only words
  whose address is known in advance count, so compile the shader's IR with `-O3 -mllvm -inline-threshold=1000000` as well, or the functions of the model get its address as an
  argument. If some instance reaches such a word in another way, all of them run again without registers (`again_without_registers 1`).
  On the Intel UHD Graphics 630 64 registers make the self-checking processors 1.4 and 2 times as fast. With 112, one of them gave wrong results there without any error, though the
  same shader is right on the software GPU, so 64 is the limit. Always compare a few instances with the processor, as `generator gpu` does.
- Windows resets a GPU that is busy for two seconds, so each call is kept to about a third of a second.

### Tests without a testbench (`executive/`)

A testbench with `#` delays and waits can't run there, but most of what it does can be clocked logic. `executive/test_executive.sv` is a module for that: it
makes the clocks (any periods and phases), the reset and timers, runs a list of tests over and over with new random numbers from the copy's seed, ends a test that hangs, and keeps
the first failing test and its time. With each edge of the GPU's clock it jumps to the next moment at which something changes, so long delays cost nothing.

| In a testbench | Here |
| --- | --- |
| `always #7 clk = ~clk;` | `half[c] = 7`, which may be random in each copy |
| `#6 rst = 0;` | `reset_for = 6` |
| `#300 x = 1;` | a timer: `arm[i]`, `delay[i] = 300`, then `fired[i]` |
| `wait (y);`, `@(posedge clk)` in a row | a state machine at the edges of a clock |
| `$display`, `$finish` | `bad`, `over`, and the kept test and time |

`executive/queue_test.sv` is the example: a queue between two clocks from Hunter's generator, with four tests. `executive/repeat.sv` repeats one copy in an ordinary
simulation (`+seed=3 +cycles=5000`), where waveforms and `$display` work. `tests/executive.cmake` has all commands.

It can't express classes, constrained randomization, strings, files, `fork`, queues and maps of changing size, `real`, or tasks that wait: a sequence becomes a state
machine that somebody has to write. `initial` blocks without delays work, but only once, not for each test. Clocks of fractions need a finer unit.

| File | What it does |
| --- | --- |
| `llvm_ir.*` | Reads the IR. Pointers are 32-bit byte addresses in the memory of one instance; constants are shared and start at 0x80000000 |
| `interpret.*` | Runs IR on the processor: the constructor of the model, whose memory every instance starts from, and with `--interpret` the whole test |
| `to_wgsl.*` | Writes the shader: blocks become loops and conditions, wide numbers arrays of words, calls through pointers a `switch` |
| `device.*` | wgpu-native |
| `../compiler/cpp_codegen_gpu.inc`, `velosim_gpu_test.hpp` | The test program |

On an Intel UHD Graphics 630 (a processor's own GPU, of 2020; Windows, Vulkan) with 65536 instances, in million instance-cycles per second, beside one thread of its
i5-10505 at -O3 while the PC was fully busy with other work, so the thread is faster on a quiet PC:

| Design | GPU | One thread | First preparation |
| --- | --- | --- | --- |
| State machine | 209 | 23.2 | 1.0 s |
| Small processor, one instruction at a time | 120 | 8.3 | 3.0 s |
| The same with a pipeline | 95 | 7.3 | 4.8 s |
| Cache | 26.5 | 4.8 | 3.9 s |

Against all twelve threads, busy with Hunter as well: 1.3 times as fast for the small processor, 0.4 times for the cache. Both at once do twice the work of the threads alone for the
small processor, but the threads get about a third slower, probably because they share the memory. The GPU program itself needs 1% of a thread.

The driver keeps shaders, so the next start takes 0.3 s. `gpu_model_ops` took 88 s once. The best number of instances depends on the design: the four above
want 4096 or more, but the self-checking processors of `generator gpu` (2.2 KB for each instance) are fastest with 1024 to 2048 and five times slower with 16384. That GPU takes at most 256 MB
of memory for all instances together. DirectX 12 doesn't work: the HLSL that wgpu v22 writes for arrays is refused (X3017). Use `--backend vulkan` on Windows.

Tests: `gpu_model_ops` (arithmetic, memory, loops, calls, maps) and `gpu_model_design` (a queue that checks itself, right and with a rare fault; needs
`VELOSIM_CSHARP_CLI`). Both compare the processor, the interpreter and, if there is one, the GPU.
