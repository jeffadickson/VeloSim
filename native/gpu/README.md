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

With native `wgpu-native` GPU execution enabled (Vulkan / DX12 / Metal):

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
  4-state (`aval`/`bval`), synchronous `body`, continuous assigns, direct signal targets.
  Memories, signed arithmetic, dynamic containers, and DPI-C are explicitly rejected.
- **Oracle parity:** Every batch mode is checked bit-for-bit against the independent
  scalar oracle (`eval_scalar_cycles`).
