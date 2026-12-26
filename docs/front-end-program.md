# The C# front end as a program

`vfe-cs` reads SystemVerilog and writes the `.uhdm` file that `velosim_csharp_uhdm` turns into a model. Its standard build is a
native program, compiled ahead of time with .NET's NativeAOT. It needs no .NET to run and starts at once:

```sh
cd velosim-frontend/csharp
dotnet publish -c Release src/Vfe.Cli -o ~/vfe
~/vfe/vfe-cs --uhdm design.uhdm --top my_top design.sv
```

| Command, in velosim-frontend/csharp | Makes | Needs |
|---|---|---|
| `dotnet publish -c Release src/Vfe.Cli -o DIR` | `vfe-cs`, native | a linker: clang or gcc and zlib's headers, Xcode's tools, or Visual C++ |
| `dotnet publish -c Release -p:EnableAot=false src/Vfe.Cli -o DIR` | `vfe-cs.dll` | nothing more, but .NET to run it |
| `dotnet build -c Release src/Vfe.Cli` | `vfe-cs.dll` in `src/Vfe.Cli/bin/Release/net11.0` | nothing more, but .NET to run it |

The native program is built for the system that builds it. Use `dotnet build` while changing the front end: it takes seconds, and
debuggers and .NET's profilers work with it.

VeloSim's scripts take either one. `VELOSIM_CSHARP_CLI` (CMake and the campaign), `VFE` (fuzz tests, proofs, random designs) and
`--cli` (UVM) may name `vfe-cs` or `vfe-cs.dll`. `.dll` files are started with .NET, anything else directly. A campaign's
snapshot, `csharp/cli`, holds the native `vfe-cs` alone, or `vfe-cs.dll` with its libraries.

## What was compared

On 2026-12-26, with the front end of ed404d6 on x86-64 Linux, both kinds gave the same exit codes and messages and the same
`.uhdm` files, byte for byte, on 4,003 sources: Verilator's `t/*.v` and `t/*.sv`, `tests/native/*.sv` and old crash cases. So
did 28 whole designs. Code nested too deeply gets the same error from both. Four processors, seconds and peak memory:

| Design | `.uhdm` | Native | With .NET |
|---|---|---|---|
| AES | 0.2 MB | 0.03 s, 25 MB | 0.6 s, 61 MB |
| VeeR EH1 | 16 MB | 1.4 s, 297 MB | 4.3 s, 337 MB |
| VeeR EH2 | 48 MB | 4.3 s, 612 MB | 9.7 s, 659 MB |
| XiangShan | 226 MB | 17 s, 2.5 GB | 20 s, 2.6 GB |
| XuanTie C910 | 325 MB | 27 s, 3.6 GB | 30 s, 3.6 GB |
| NVDLA | 733 MB | 56 to 66 s, 6.8 GB | 61 to 67 s, 6.9 GB |

EH2 and the smaller designs were timed with four running at once in the .NET column. NVDLA's native times are from before
`OptimizationPreference` was set to `Speed`, which saves about 5% on the C910.
