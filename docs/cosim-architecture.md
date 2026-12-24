# Cross-Target Cosimulation, Static Mock Models & Zero-VPI Internal Inspection

VeloSim provides a single, high-speed, **static-allocation-first** cosimulation and listener architecture shared identically across **C++20**, **Rust (`#![forbid(unsafe_code)]` core)**, and **C# 15 / .NET 11 (zero-`unsafe` core)**.

## 1. Design Principles

1. **Maximum hot-loop speed (zero VPI overhead):**
   - Device ports are described declaratively once (`describe_ports`) and bound to dense integer signal IDs at attach time.
   - Per-cycle evaluation passes flat arrays of VeloSim's canonical 16-byte IEEE 1800 4-state `W4(aval, bval)` word (`vs_cosim_w4` in C/C++, `#[repr(C)] W4` in Rust, `[StructLayout(LayoutKind.Sequential)] W4` in C#) — zero string lookups, zero handle boxing, and zero heap allocations in the hot loop.
2. **Static allocations as a first-class guarantee:**
   - Every cosim device reports its exact workspace layout via `query_layout()` (`state_bytes`, `state_align`, capability flags).
   - In **strict static mode** (`allow_heap = false`, the default), the host provides a single 64-byte-aligned static slab and passes `alloc = NULL` to `init()`. Any attempt by the model to dynamically allocate fails closed with `VS_COSIM_ERR_HEAP_FORBIDDEN`.
   - Because 100% of device state resides in the contiguous slab, **atomic DUT + device `Snapshot()`/`Restore()`** works out of the box alongside VeloSim's microsecond time-travel (`VS-RTL-TIMETRAVEL-001`).
3. **Hard error, leak, overrun, and crash detection:**
   - **Leading & trailing 64-byte guard canaries** bracket the aligned static slab and catch buffer underruns/overruns (`VS_COSIM_ERR_CANARY_CORRUPTED`).
   - **Tracked host allocator** (opt-in `allow_heap = true` for sparse multi-GB models) enforces a hard `max_heap_bytes` ceiling (`VS_COSIM_ERR_OOM`), per-block head/tail canaries, and deterministic zero-leak verification on teardown (`VS_COSIM_ERR_MEMORY_LEAK`).
   - **Structured error codes & slab-resident diagnostics:** C++ exceptions are trapped at the `extern "C"` boundary (`VS_COSIM_ERR_EXCEPTION`) and returned with non-allocating `last_error()` messages.
   - **Optional POSIX signal fault guard** (`CosimOptions::guard_signals = true` on C++ host) traps `SIGSEGV`/`SIGBUS`/`SIGFPE`/`SIGILL`/`SIGABRT` and reports `VS_COSIM_ERR_CRASH` with exact device name, phase, and simulation timestamp. On Windows the same option traps the matching exceptions (access violation, illegal instruction, divide by zero, ...) and `abort()`; `abort()` is trapped only if host and plugin share the C runtime DLL (`/MD`, `-fms-runtime-lib=dll`).
   - **CI Sanitizer Qualification:** `velosim_cosim_tests` runs under `-DVELOSIM_SANITIZERS=ON` (ASan + UBSan + LSan).

## 2. Static-Allocated Mock Model Library (`native/cosim/models/`)

All shipped mock models are **100% static-slab allocated** (`VS_COSIM_CAP_STATIC_ONLY | VS_COSIM_CAP_SNAPSHOT | VS_COSIM_CAP_BACKDOOR`), compile both header-only and as shared plugins, and support instant `memcpy` `snapshot()`/`restore()` plus strict `X`/`Z` and bounds checks:

| Model | Header / Plugin | Key Capabilities |
|---|---|---|
| **StaticDram** | [`static_dram.hpp`](../native/cosim/models/static_dram.hpp) / `libvelosim_dram` | Pipelined valid/ready bus, configurable `read_latency`, `row_miss_penalty`, multi-bank open-row tracking, 4-state `wstrb[3:0]`, backdoor R/W & `$readmemh` `load_hex` |
| **StaticUart** | [`static_uart.hpp`](../native/cosim/models/static_uart.hpp) / `libvelosim_uart` | Full-duplex TX/RX valid/ready byte streams, configurable `loopback` + `latency`, static circular TX capture log (`read_mem`) & RX byte injection (`write_mem`) |
| **StaticSpiFlash** | [`static_spi_flash.hpp`](../native/cosim/models/static_spi_flash.hpp) / `libvelosim_spi_flash` | Mode-0 SPI NOR Flash (JEDEC `0x9F` RDID, `0x03` READ, `0x06` WREN, `0x04` WRDI, `0x05` RDSR, `0x02` PAGE PROGRAM), Hi-Z MISO when `cs_n=1`, backdoor & `$readmemh` `load_hex` |
| **StaticAxi4LiteSlave** | [`static_axi4lite_slave.hpp`](../native/cosim/models/static_axi4lite_slave.hpp) / `libvelosim_axi4lite` | Decoupled AW/W/B and AR/R channels (AW-first, W-first, or simultaneous), configurable `read_wait`/`write_wait`, 4-state `wstrb`, `OKAY`/`SLVERR` or strict `VS_COSIM_ERR_ADDR_OOB`, backdoor & `load_hex` |

## 3. Isolated Worker-Process Execution (`velosim_cosim_worker` + `libvelosim_cosim_isolated`)

For untrusted, WIP, or safety-critical C++ cosim plugins (especially when driving from a C# GUI or long-running testbench), any `velosim_cosim.h` plugin can run in a **separate OS child process** over anonymous shared memory (`velosim_cosim_shm.h`; unlinked POSIX memory, or an unnamed section on Windows):

- **Zero untrusted code in the parent address space:** the parent never loads the target plugin (even port discovery runs via `velosim_cosim_worker --describe`).
- **Crash survival:** a real `SIGSEGV`/`SIGBUS`/`SIGFPE`/`SIGILL`/`SIGABRT` terminates only the child worker; the parent C++, C#, or Rust host stays 100% alive, captures stderr + signal (or Windows exception) details, and receives `VS_COSIM_ERR_CRASH`.
- **Hang protection:** infinite loops are killed (`SIGKILL` / `TerminateProcess`) after `timeout_ms` and reaped cleanly with zero zombie processes. Starting the worker and loading the plugin file has a separate 30-second limit, since a program's first launch can be slow.
- **No orphans on Windows:** a job object ends the worker if the host process dies.
- **One-liner across all three targets:**
  - C++: `session.attachIsolatedPlugin("dram0", isolatedProxy, workerExe, dramLib, "dram_", config, opts, timeoutMs)`
  - C#: `session.AttachIsolatedPlugin("dram0", isolatedProxy, workerExe, dramLib, "dram_", config, opts, timeoutMs)`
  - Rust: `session.attach_isolated_plugin("dram0", isolatedProxy, workerExe, dramLib, "dram_", config, opts, timeoutMs)`

### Windows notes

- Plugins are DLLs: `velosim_dram.dll`, `velosim_uart.dll`, and so on, with `velosim_cosim_isolated.dll` and `velosim_cosim_worker.exe`. Build them with `tools\build-windows.ps1`; no WSL is needed.
- Paths are UTF-8. A plugin given with a folder may keep the DLLs it depends on next to it.
- `velosim_cosim_host.hpp` includes `<windows.h>`, whose `IN` and `OUT` macros can clash with HDL port names, so include the generated model header first.

## 4. Exporting & Running Across Targets (`--cosim`)

Export any structural RTL IR with `--cosim`:

```sh
# C++20 SDK (copies velosim_cosim.h, velosim_cosim_host.hpp, models/static_dram.hpp)
VeloSim.Tools rtl-export design.rtl.json --top dram_controller --output-dir out/cpp --target cpp --cosim

# C# 15 / .NET 11 SDK (core Vdram_controller.csproj stays 100% zero-unsafe; cosim_ffi/ is opt-in)
VeloSim.Tools rtl-export design.rtl.json --top dram_controller --output-dir out/cs --target csharp --cosim

# Rust 2021 SDK (core crate stays #![forbid(unsafe_code)]; cosim_ffi/ workspace crate is opt-in)
VeloSim.Tools rtl-export design.rtl.json --top dram_controller --output-dir out/rs --target rust --cosim
```

All three targets load the **exact same** compiled `libvelosim_dram.so` binary and produce bit-for-bit identical simulation results, verified in [`tests/VeloSim.Tests/RtlCosimTests.cs`](../tests/VeloSim.Tests/RtlCosimTests.cs).

## 4. Zero-VPI C# GUI Internal Inspection & SharpTestBench Integration

Every generated C# model (`V<top>`) exposes direct, zero-VPI, zero-`unsafe` internal inspection with zero allocation in the UI frame loop:

```csharp
var dut = new Vdram_controller();
var obs = new SimObserverHost<Vdram_controller>(dut);
obs.OnValueChange("state", ev => Console.WriteLine($"state -> {ev.Value.A} @ {ev.Time}"));

// Capture ALL ports + internal registers in one stack-allocated Span<W4> copy (0 GC allocations):
Span<W4> snapshot = stackalloc W4[dut.SignalCount];
obs.CopySignals(snapshot);

// Page through internal memories for live GUI memory viewers:
Span<W4> memPage = stackalloc W4[64];
obs.CopyMemorySlice(memId: 0, startAddr: 0, memPage);
```

- Core `V<top>.Eval()` remains untouched when no observer or cosim session is attached (zero overhead).
- `V<top>`'s `IVpiModel` (`SignalCount`, `Signals`, `GetSignalW4`, `PutSignalW4`, `CopySignals`, `CopyMemorySlice`, `Snapshot`/`Restore`) maps directly onto SharpTestBench's `IDirectSimModel` without VPI or native FFI, while `cosim_ffi/CosimSession<V<top>>` lets SharpTestBench or a C# GUI attach shared C++ mock devices (like `libvelosim_dram.so`) alongside C# protocol VIPs and scoreboards.
