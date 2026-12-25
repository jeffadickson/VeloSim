using System.Text.Json;
namespace VeloSim;

public static class RtlExternalSdk
{
    public const string CMakeCpp26StandardBlock = """
        include(CheckCXXCompilerFlag)
        if("cxx_std_26" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
          set(CMAKE_CXX_STANDARD 26)
          set(CMAKE_CXX_STANDARD_REQUIRED ON)
        else()
          if(MSVC)
            check_cxx_compiler_flag("/std:c++latest" VELOSIM_HAS_CXX26_FLAG)
          else()
            check_cxx_compiler_flag("-std=c++26" VELOSIM_HAS_CXX26_FLAG)
          endif()
          if(VELOSIM_HAS_CXX26_FLAG)
            set(CMAKE_CXX_STANDARD 26)
            set(CMAKE_CXX_STANDARD_REQUIRED OFF)
            if(NOT CMAKE_CXX26_STANDARD_COMPILE_OPTION)
              if(MSVC)
                add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>)
              else()
                add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-std=c++26>)
              endif()
            endif()
          elseif("cxx_std_23" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
            set(CMAKE_CXX_STANDARD 23)
            set(CMAKE_CXX_STANDARD_REQUIRED ON)
          else()
            set(CMAKE_CXX_STANDARD 20)
            set(CMAKE_CXX_STANDARD_REQUIRED ON)
          endif()
        endif()
        set(CMAKE_CXX_EXTENSIONS OFF)
        """;

    public static async Task<string> ExportAsync(string ir, string top, string directory, CancellationToken token = default, RtlStateMode stateMode = RtlStateMode.FourState, RtlTargetLanguage target = RtlTargetLanguage.Cpp, RtlDesignLimits? limits = null, bool enableCoverage = false, int threads = 1, bool enableVpi = false, int lanes = 1, bool enableCosim = false)
    {
        if (threads is < 1 or > 64) throw new ArgumentOutOfRangeException(nameof(threads), "Thread count must be 1..64.");
        if (lanes is not (1 or 4 or 8)) throw new ArgumentOutOfRangeException(nameof(lanes), "SIMD --lanes must be 1, 4, or 8.");
        if (lanes > 1)
        {
            if (threads > 1) throw new ArgumentException("Lockstep SIMD --lanes > 1 cannot be combined with --threads > 1.");
            if (enableCoverage) throw new ArgumentException("Lockstep SIMD --lanes > 1 cannot be combined with --coverage.");
            if (enableVpi) throw new ArgumentException("Lockstep SIMD --lanes > 1 cannot be combined with --vpi.");
            if (enableCosim) throw new ArgumentException("Lockstep SIMD --lanes > 1 cannot be combined with --cosim.");
        }
        var effectiveLimits = limits ?? RtlDesignLimits.Bounded;
        if (new FileInfo(ir).Length > effectiveLimits.MaxIrBytes) throw new ArgumentException($"RTL IR exceeds {effectiveLimits.MaxIrBytes / (1024 * 1024)} MiB.");
        string json = await File.ReadAllTextAsync(ir, token).ConfigureAwait(false);
        var design = RtlDesign.Parse(json, effectiveLimits);
        directory = Path.GetFullPath(directory);
        for (DirectoryInfo? parent = new(directory); parent is not null; parent = parent.Parent)
        {
            if (OperatingSystem.IsMacOS() && parent.FullName is "/var" or "/tmp" or "/etc") continue;
            if (parent.Exists && (parent.Attributes & FileAttributes.ReparsePoint) != 0) throw new IOException("External SDK output cannot traverse a symbolic link or reparse point.");
        }
        if (Directory.Exists(directory) && Directory.EnumerateFileSystemEntries(directory).Any()) throw new ArgumentException("External SDK output directory must be empty.");

        if (target == RtlTargetLanguage.CSharp)
        {
            if (threads > 1) throw new ArgumentException("Multi-threaded --threads > 1 export is currently supported only on the cpp target.");
            return lanes > 1
                ? await ExportCSharpSimdAsync(design, json, top, directory, stateMode, lanes, token).ConfigureAwait(false)
                : await ExportCSharpAsync(design, json, top, directory, stateMode, enableVpi, enableCosim, token).ConfigureAwait(false);
        }
        if (target == RtlTargetLanguage.Rust)
        {
            if (threads > 1) throw new ArgumentException("Multi-threaded --threads > 1 export is currently supported only on the cpp target.");
            return lanes > 1
                ? await ExportRustSimdAsync(design, json, top, directory, stateMode, lanes, token).ConfigureAwait(false)
                : await ExportRustAsync(design, json, top, directory, stateMode, enableVpi, enableCosim, token).ConfigureAwait(false);
        }
        if (lanes > 1)
            return await ExportCppSimdAsync(design, json, top, directory, stateMode, lanes, token).ConfigureAwait(false);

        string header = design.EmitModelHeader(top, stateMode, enableCoverage, threads);
        string? runtime = null;
        string? cosimDir = null;
        for (var parent = new DirectoryInfo(Environment.CurrentDirectory); parent is not null; parent = parent.Parent)
        {
            if (runtime is null && File.Exists(Path.Combine(parent.FullName, "native/rtl/external_model.h")))
                runtime = Path.Combine(parent.FullName, "native/rtl");
            if (cosimDir is null && File.Exists(Path.Combine(parent.FullName, "native/cosim/velosim_cosim.h")))
                cosimDir = Path.Combine(parent.FullName, "native/cosim");
            if (runtime is not null && (!enableCosim || cosimDir is not null)) break;
        }
        if (runtime is null) throw new IOException("Run rtl-export from a VeloSim checkout containing native/rtl/external_model.h.");
        if (enableCosim && cosimDir is null) throw new IOException("Run rtl-export --cosim from a VeloSim checkout containing native/cosim/velosim_cosim.h.");
        Directory.CreateDirectory(directory);
        await File.WriteAllTextAsync(Path.Combine(directory, "V" + top + ".h"), header, token).ConfigureAwait(false);
        foreach (string file in new[] { "runtime.h", "external_model.h", "gzip_stream.h", "vcd_trace.h", "checkpoint.h", "vpi_user.h", "svdpi.h", "vpi.cpp" }) File.Copy(Path.Combine(runtime, file), Path.Combine(directory, file));
        if (design.Timed) File.Copy(Path.Combine(runtime, "hdl_scheduler.h"), Path.Combine(directory, "hdl_scheduler.h"));
        if (threads > 1) File.Copy(Path.Combine(runtime, "thread_pool.h"), Path.Combine(directory, "thread_pool.h"));
        if (enableCosim)
        {
            foreach (string cf in new[] { "velosim_cosim.h", "velosim_cosim_host.hpp", "velosim_cosim_shm.h", "velosim_cosim_isolated.hpp" })
                File.Copy(Path.Combine(cosimDir!, cf), Path.Combine(directory, cf));
            Directory.CreateDirectory(Path.Combine(directory, "models"));
            foreach (string mf in new[] { "static_dram.hpp", "static_uart.hpp", "static_spi_flash.hpp", "static_axi4lite_slave.hpp" })
                File.Copy(Path.Combine(cosimDir!, "models", mf), Path.Combine(directory, "models", mf));
        }
        await File.WriteAllTextAsync(Path.Combine(directory, "design.rtl.json"), json, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory,"timing-diagnostics.txt"),
            "Conservative timed-process analysis; warnings do not prove races, and absence does not prove race freedom.\n"+string.Join('\n',design.TimingDiagnostics)+"\n",token).ConfigureAwait(false);
        int maxWordBits = design.MaxWordBits;
        string wideDef = maxWordBits > 256
            ? $"\ntarget_compile_definitions(velosim_vpi PUBLIC VSRTL_MAX_WORD_BITS={maxWordBits})\nset_target_properties(velosim_vpi PROPERTIES OUTPUT_NAME \"velosim_vpi_w{maxWordBits}\")"
            : "";
        string cmake = $$"""
            cmake_minimum_required(VERSION 3.25)
            project(VeloSimExternal LANGUAGES C CXX)
            {{CMakeCpp26StandardBlock}}
            set(CMAKE_BUILD_RPATH_USE_ORIGIN TRUE)
            if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
              # Clang does not link its 128-bit division helpers by itself here.
              execute_process(COMMAND "${CMAKE_CXX_COMPILER}" --print-resource-dir OUTPUT_VARIABLE _clang_res OUTPUT_STRIP_TRAILING_WHITESPACE)
              if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "ARM64")
                set(_clang_arch aarch64)
              else()
                set(_clang_arch x86_64)
              endif()
              find_library(_clang_builtins NAMES clang_rt.builtins-${_clang_arch} PATHS "${_clang_res}/lib/windows" NO_DEFAULT_PATH)
              if(_clang_builtins)
                link_libraries("${_clang_builtins}")
              endif()
            endif()
            add_library(velosim_vpi SHARED vpi.cpp)
            target_compile_definitions(velosim_vpi PRIVATE VELOSIM_VPI_BUILD){{wideDef}}
            if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
              target_compile_options(velosim_vpi PRIVATE -fno-semantic-interposition)
            endif()
            target_link_libraries(velosim_vpi PRIVATE ${CMAKE_DL_LIBS})
            target_include_directories(velosim_vpi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
            if(DEFINED VELOSIM_HOST_SOURCE)
              add_executable(velosim_host ${VELOSIM_HOST_SOURCE})
              target_link_libraries(velosim_host PRIVATE velosim_vpi ${CMAKE_DL_LIBS})
            endif()
            """;
        await File.WriteAllTextAsync(Path.Combine(directory, "CMakeLists.txt"), cmake, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "README.md"), """
            # VeloSim external model SDK

            Build from any directory with CMake and Ninja (C/C++26 with std::simd):
            cmake -S /path/to/sdk -B /path/to/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVELOSIM_HOST_SOURCE=/absolute/path/to/host.cpp
            cmake --build /path/to/build --parallel 4

            The C++ word ABI is version2; recompile hosts and keep matching headers/runtime together.
            Include the generated V<top>.h in your host. Drive input port proxies,
            call eval() explicitly for settle/clock transitions, and final() once.
            One eval samples input changes as one event batch. The designated
            primary clock, when present, starts at zero; other logic inputs start X and bit inputs
            start zero (in --two-state mode, all signals start zero and X/Z inputs coerce to zero).
            Clockless models have no synthetic clock: eval() settles their DAG on startup and input changes.
            Bit inputs and destinations convert X/Z bits to zero.
            Use bits() for X/Z and wide words (256-bit default; 512-bit when exported with --large-design); uint64 conversion rejects unknown or overflowing values.
            Use openVcd()/openVcdGz()/dumpVcd()/closeVcd() for IEEE 1364 hierarchical 4-state VCD and RFC 1952 .vcd.gz waveform output,
            saveCheckpoint()/restoreCheckpoint() for versioned binary checkpoints,
            loadMemoryHex()/loadMemoryBin() for IEEE 1364 $readmemh/$readmemb memory initialization,
            and coveragePoints()/toggleCoverage()/covergroups()/propertyStats()/writeCoverageJson() when exported with --coverage.
            loadVpi() accepts a native plugin with a null-terminated exported
            vlog_startup_routines table before the first eval().
            The VPI subset supports signal lookup, metadata, identity, immediate
            input deposits, force/release, memory handles, radix/vector/scalar values, and start/end/value/read-only/read-write/after-delay
            callbacks. IEEE 1800 Annex I svdpi.h core types and scalar DPI-C C imports are supported.
            Models whose manifest says explicit-time include hdl_scheduler.h.
            Their timeInc()/eval() host sequence executes queued older events
            before applying new input values at the host tick. Query eventsPending()
            and nextTimeSlot() on that generated model; advance by nextTimeSlot()-time().
            design.rtl.json time_precision, when present, is the decimal seconds
            exponent of a host tick. The bounded scheduler supports active/inactive/NBA,
            integer/runtime-integer and quantized decimal literal delays, signal waits
            and explicit/implicit sensitivity. Other SV regions, named fork scopes,
            timed calls, time-suffixed/runtime-real delays and general net resolution
            still require separate implementation/qualification.
            timing-diagnostics.txt records conservative process hazards. Warnings
            do not prove races; absence does not prove race freedom.
            Models and handles belong to their creating thread.
            Concatenation NBA targets require distinct destination words and at
            most 256 total assigned bits (512 in wide mode).
            Known bases for indexed reads and selected writes are limited to
            0..INT32_MAX; larger known bases throw before sequential updates commit.

            Linux/WSL GCC/Clang builds with unsigned __int128 limb products are qualified. Keep the host and shared runtime together
            when relocating the Linux build; the build RPATH uses $ORIGIN.
            Other platforms require separate qualification.
            external-model.json input paths are relative to this SDK directory;
            SHA-256 hashes cover the generated/copied input files, excluding the
            manifest itself and any files you add later.
            """, token).ConfigureAwait(false);
        var inputPaths = new List<string> { "V" + top + ".h", "runtime.h", "external_model.h", "gzip_stream.h", "vcd_trace.h", "checkpoint.h", "vpi_user.h", "svdpi.h", "vpi.cpp", "design.rtl.json", "CMakeLists.txt", "README.md" };
        if (design.Timed) inputPaths.Add("hdl_scheduler.h");
        if (threads > 1) inputPaths.Add("thread_pool.h");
        if (enableCosim) inputPaths.AddRange(["velosim_cosim.h", "velosim_cosim_host.hpp", "velosim_cosim_shm.h", "velosim_cosim_isolated.hpp", "models/static_dram.hpp", "models/static_uart.hpp", "models/static_spi_flash.hpp", "models/static_axi4lite_slave.hpp"]);
        inputPaths.Add("timing-diagnostics.txt");
        var inputs = inputPaths.Select(p => ArtifactMetadata.Fingerprint(Path.Combine(directory, p))).ToArray();
        string manifest = Path.Combine(directory, "external-model.json");
        var names = design.ExternalPortNames();
        bool twoState = stateMode == RtlStateMode.TwoState;
        string semantics = (twoState ? "two-state; " : "") + (enableCoverage ? "coverage; " : "") + (enableCosim ? "cosim; " : "") + (threads > 1 ? $"threads={threads}; " : "") + (design.Timed ? "bounded explicit-time processes; active/inactive/NBA; serial; explicit eval" : design.CombinationalOnly ? "clockless acyclic settling; serial; explicit eval" : "bounded input-edge processes; serial; explicit eval");
        var contract = new ExternalManifestContract("velosim.external.model.v2", 2, maxWordBits, top, "V" + top,
            semantics,
            design.Signals.Where(s => s.Direction != "internal").Select(s => new ExternalPortContract(s.Name, s.Width, s.Signed, twoState || s.TwoState, s.Direction, names[s.Name])).ToArray(),
            inputs.Select(input => new ExternalInputContract(Path.GetRelativePath(directory, input.Path).Replace('\\', '/'), input.Sha256)).ToArray());
        await File.WriteAllBytesAsync(manifest, JsonSerializer.SerializeToUtf8Bytes(contract, ManifestJsonContext.Default.ExternalManifestContract), token).ConfigureAwait(false);
        return manifest;
    }

    private static async Task<string> ExportCSharpAsync(RtlDesign design, string json, string top, string directory, RtlStateMode stateMode, bool enableVpi, bool enableCosim, CancellationToken token)
    {
        string modelCs = design.EmitCSharpModel(top, stateMode);
        string runtimeCs = RtlDesign.EmitCSharpRuntime();
        Directory.CreateDirectory(directory);
        string modelFile = "V" + top + ".cs";
        string csprojFile = "V" + top + ".csproj";
        await File.WriteAllTextAsync(Path.Combine(directory, modelFile), modelCs, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "VeloSimRuntime.cs"), runtimeCs, token).ConfigureAwait(false);
        var compileRemovals = new List<string>();
        if (enableVpi) compileRemovals.Add("    <Compile Remove=\"vpi_ffi/**\" />");
        if (enableCosim) compileRemovals.Add("    <Compile Remove=\"cosim_ffi/**\" />");
        string excludeFfi = compileRemovals.Count > 0 ? "\n  <ItemGroup>\n" + string.Join("\n", compileRemovals) + "\n  </ItemGroup>" : "";
        await File.WriteAllTextAsync(Path.Combine(directory, csprojFile), $"""
            <Project Sdk="Microsoft.NET.Sdk">
              <PropertyGroup>
                <TargetFramework>net11.0</TargetFramework>
                <ImplicitUsings>disable</ImplicitUsings>
                <Nullable>enable</Nullable>
                <LangVersion>15.0</LangVersion>
                <AnalysisLevel>11.0</AnalysisLevel>
                <Deterministic>true</Deterministic>
                <OptimizationPreference>Speed</OptimizationPreference>
              </PropertyGroup>{excludeFfi}
            </Project>
            """, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "design.rtl.json"), json, token).ConfigureAwait(false);
        var inputPaths = new List<string> { modelFile, "VeloSimRuntime.cs", csprojFile, "design.rtl.json", "README.md" };
        if (enableVpi)
        {
            string? runtimeDir = null;
            for (var parent = new DirectoryInfo(Environment.CurrentDirectory); parent is not null; parent = parent.Parent)
                if (File.Exists(Path.Combine(parent.FullName, "native/rtl/vpi_user.h"))) { runtimeDir = Path.Combine(parent.FullName, "native/rtl"); break; }
            if (runtimeDir is null) throw new IOException("Run rtl-export --target csharp --vpi from a VeloSim checkout containing native/rtl/vpi_user.h.");
            File.Copy(Path.Combine(runtimeDir, "vpi_user.h"), Path.Combine(directory, "vpi_user.h"));
            Directory.CreateDirectory(Path.Combine(directory, "vpi_ffi"));
            string ffiProj = $"V{top}.VpiFfi.csproj";
            await File.WriteAllTextAsync(Path.Combine(directory, "vpi_ffi", ffiProj), RtlDesign.EmitCSharpVpiFfiCsproj(top), token).ConfigureAwait(false);
            await File.WriteAllTextAsync(Path.Combine(directory, "vpi_ffi", "VpiFfiHost.cs"), RtlDesign.EmitCSharpVpiFfiHost(top), token).ConfigureAwait(false);
            await File.WriteAllTextAsync(Path.Combine(directory, "vpi_ffi", "velosim_vpi_trampoline.c"), RtlDesign.EmitCSharpVpiTrampolineC(), token).ConfigureAwait(false);
            inputPaths.AddRange(["vpi_user.h", $"vpi_ffi/{ffiProj}", "vpi_ffi/VpiFfiHost.cs", "vpi_ffi/velosim_vpi_trampoline.c"]);
        }
        if (enableCosim)
        {
            string? cosimDir = null;
            for (var parent = new DirectoryInfo(Environment.CurrentDirectory); parent is not null; parent = parent.Parent)
                if (File.Exists(Path.Combine(parent.FullName, "native/cosim/velosim_cosim.h"))) { cosimDir = Path.Combine(parent.FullName, "native/cosim"); break; }
            if (cosimDir is null) throw new IOException("Run rtl-export --target csharp --cosim from a VeloSim checkout containing native/cosim/velosim_cosim.h.");
            File.Copy(Path.Combine(cosimDir, "velosim_cosim.h"), Path.Combine(directory, "velosim_cosim.h"));
            Directory.CreateDirectory(Path.Combine(directory, "cosim_ffi"));
            string cosimProj = $"V{top}.CosimFfi.csproj";
            await File.WriteAllTextAsync(Path.Combine(directory, "cosim_ffi", cosimProj), RtlDesign.EmitCSharpCosimFfiCsproj(top), token).ConfigureAwait(false);
            await File.WriteAllTextAsync(Path.Combine(directory, "cosim_ffi", "CosimHost.cs"), RtlDesign.EmitCSharpCosimFfiHost(top), token).ConfigureAwait(false);
            inputPaths.AddRange(["velosim_cosim.h", $"cosim_ffi/{cosimProj}", "cosim_ffi/CosimHost.cs"]);
        }
        string vpiReadme = enableVpi
            ? $"""

            ### VPI Support
            - **100% Safe Managed C# VPI:** Wrap `new V{top}()` in `VpiSession<V{top}>` for safe signal/memory introspection and `StartOfSimulation`/`ValueChange`/`ReadWriteSynch`/`ReadOnlySynch`/`AfterDelay`/`EndOfSimulation` callbacks with zero `unsafe` code.
            - **IEEE 1800 C-ABI VPI (`vpi_ffi/`):** Compile `vpi_ffi/velosim_vpi_trampoline.c` (`gcc -shared -fPIC -O2 -I. vpi_ffi/velosim_vpi_trampoline.c -ldl -o libvelosim_vpi_trampoline.so`) and reference `vpi_ffi/V{top}.VpiFfi.csproj` to load C/C++/PLI/cocotb `vlog_startup_routines` plugins via `VpiFfiHost.LoadVpi()` while keeping `V{top}.csproj` 100% safe managed C#.
            """
            : $"""

            ### Safe Managed C# VPI & Zero-VPI Internal Inspection
            Wrap `new V{top}()` in `VpiSession<V{top}>` or `SimObserverHost<V{top}>` (zero VPI, zero `unsafe`) for signal/memory introspection, `CopySignals(Span<W4>)` bulk GUI inspection, and listeners. Re-export with `--vpi` or `--cosim` to also generate opt-in FFI hosts.
            """;
        string cosimReadme = enableCosim
            ? $"""

            ### Native C++ Cosimulation (`cosim_ffi/`)
            Reference `cosim_ffi/V{top}.CosimFfi.csproj` to attach `velosim_cosim.h` C++ mock models (e.g., `libvelosim_dram.so`) via `CosimSession<V{top}>` with static-slab guard canaries, tracked leak-checking allocation, flat `W4` pin transport, listeners, and atomic DUT+device snapshots while keeping `V{top}.csproj` 100% safe managed C#.
            """
            : "";
        await File.WriteAllTextAsync(Path.Combine(directory, "README.md"), $"""
            # VeloSim C# model SDK (V{top})

            Zero-dependency .NET 11 library targeting VeloSim's register-resident {(stateMode == RtlStateMode.TwoState ? "2-state (W2)" : "4-state (16-byte W4)")} engine.
            Reference `{csprojFile}` from your C# testbench or build with:
            dotnet build {csprojFile} -c Release
            {vpiReadme}{cosimReadme}
            """, token).ConfigureAwait(false);
        var inputs = inputPaths.Select(p => ArtifactMetadata.Fingerprint(Path.Combine(directory, p))).ToArray();
        string manifest = Path.Combine(directory, "external-model.json");
        var names = design.CSharpPortNames();
        bool twoState = stateMode == RtlStateMode.TwoState;
        string semantics = $"csharp; {(twoState ? "two-state" : "four-state")}; {(enableVpi ? "vpi; " : "")}{(enableCosim ? "cosim; " : "")}{(design.Timed ? "bounded explicit-time processes; active/inactive/NBA; serial; explicit eval" : design.CombinationalOnly ? "clockless acyclic settling; serial; explicit eval" : "bounded input-edge processes; serial; explicit eval")}";
        var contract = new ExternalManifestContract("velosim.external.model.v2", 2, 64, top, "V" + top, semantics,
            design.Signals.Where(s => s.Direction != "internal").Select(s => new ExternalPortContract(s.Name, s.Width, s.Signed, twoState || s.TwoState, s.Direction, names[s.Name])).ToArray(),
            inputs.Select(input => new ExternalInputContract(Path.GetRelativePath(directory, input.Path).Replace('\\', '/'), input.Sha256)).ToArray());
        await File.WriteAllBytesAsync(manifest, JsonSerializer.SerializeToUtf8Bytes(contract, ManifestJsonContext.Default.ExternalManifestContract), token).ConfigureAwait(false);
        return manifest;
    }

    private static async Task<string> ExportRustAsync(RtlDesign design, string json, string top, string directory, RtlStateMode stateMode, bool enableVpi, bool enableCosim, CancellationToken token)
    {
        string libRs = design.EmitRustModel(top, stateMode);
        string runtimeRs = RtlDesign.EmitRustRuntime();
        Directory.CreateDirectory(Path.Combine(directory, "src"));
        await File.WriteAllTextAsync(Path.Combine(directory, "src", "lib.rs"), libRs, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "src", "runtime.rs"), runtimeRs, token).ConfigureAwait(false);
        string crateName = "velosim_" + top.ToLowerInvariant();
        var members = new List<string>();
        if (enableVpi) members.Add("\"vpi_ffi\"");
        if (enableCosim) members.Add("\"cosim_ffi\"");
        string workspaceSection = members.Count > 0 ? $"\n[workspace]\nmembers = [{string.Join(", ", members)}]\n" : "";
        await File.WriteAllTextAsync(Path.Combine(directory, "Cargo.toml"), $"""
            [package]
            name = "{crateName}"
            version = "0.1.0"
            edition = "2021"
            {workspaceSection}
            [profile.release]
            opt-level = 3
            codegen-units = 1
            """, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "design.rtl.json"), json, token).ConfigureAwait(false);
        var inputPaths = new List<string> { "Cargo.toml", "src/lib.rs", "src/runtime.rs", "design.rtl.json", "README.md" };
        if (enableVpi)
        {
            string? runtimeDir = null;
            for (var parent = new DirectoryInfo(Environment.CurrentDirectory); parent is not null; parent = parent.Parent)
                if (File.Exists(Path.Combine(parent.FullName, "native/rtl/vpi_user.h"))) { runtimeDir = Path.Combine(parent.FullName, "native/rtl"); break; }
            if (runtimeDir is null) throw new IOException("Run rtl-export --target rust --vpi from a VeloSim checkout containing native/rtl/vpi_user.h.");
            File.Copy(Path.Combine(runtimeDir, "vpi_user.h"), Path.Combine(directory, "vpi_user.h"));
            Directory.CreateDirectory(Path.Combine(directory, "vpi_ffi", "src"));
            await File.WriteAllTextAsync(Path.Combine(directory, "vpi_ffi", "Cargo.toml"), RtlDesign.EmitRustVpiFfiCargoToml(crateName), token).ConfigureAwait(false);
            await File.WriteAllTextAsync(Path.Combine(directory, "vpi_ffi", "build.rs"), RtlDesign.EmitRustVpiFfiBuildRs(), token).ConfigureAwait(false);
            await File.WriteAllTextAsync(Path.Combine(directory, "vpi_ffi", "src", "lib.rs"), RtlDesign.EmitRustVpiFfi(top), token).ConfigureAwait(false);
            inputPaths.AddRange(["vpi_user.h", "vpi_ffi/Cargo.toml", "vpi_ffi/build.rs", "vpi_ffi/src/lib.rs"]);
        }
        if (enableCosim)
        {
            string? cosimDir = null;
            for (var parent = new DirectoryInfo(Environment.CurrentDirectory); parent is not null; parent = parent.Parent)
                if (File.Exists(Path.Combine(parent.FullName, "native/cosim/velosim_cosim.h"))) { cosimDir = Path.Combine(parent.FullName, "native/cosim"); break; }
            if (cosimDir is null) throw new IOException("Run rtl-export --target rust --cosim from a VeloSim checkout containing native/cosim/velosim_cosim.h.");
            File.Copy(Path.Combine(cosimDir, "velosim_cosim.h"), Path.Combine(directory, "velosim_cosim.h"));
            Directory.CreateDirectory(Path.Combine(directory, "cosim_ffi", "src"));
            await File.WriteAllTextAsync(Path.Combine(directory, "cosim_ffi", "Cargo.toml"), RtlDesign.EmitRustCosimFfiCargoToml(crateName), token).ConfigureAwait(false);
            await File.WriteAllTextAsync(Path.Combine(directory, "cosim_ffi", "src", "lib.rs"), RtlDesign.EmitRustCosimFfi(top), token).ConfigureAwait(false);
            inputPaths.AddRange(["velosim_cosim.h", "cosim_ffi/Cargo.toml", "cosim_ffi/src/lib.rs"]);
        }
        string vpiReadme = enableVpi
            ? $"""

            ### VPI Support
            - **100% Safe Rust VPI (`#![forbid(unsafe_code)]`):** Wrap `V{top}::new()` in `{crateName}::vpi::VpiSession` for safe signal/memory introspection and `StartOfSimulation`/`ValueChange`/`ReadWriteSynch`/`ReadOnlySynch`/`AfterDelay`/`EndOfSimulation` callbacks.
            - **IEEE 1800 C-ABI VPI (`vpi_ffi/`):** Build the companion FFI crate (`cargo build --release --workspace`) to produce `lib{crateName}_vpi.so` (`cdylib`/`staticlib`/`rlib`) exporting `vpi_*` (ABI-compatible with `vpi_user.h`) and `VpiHost::load_vpi()` for `vlog_startup_routines` plugins / cocotb while keeping the core model crate strictly `#![forbid(unsafe_code)]`.
            """
            : $"""

            ### Safe Rust VPI & Zero-VPI Internal Inspection
            Wrap `V{top}::new()` in `{crateName}::vpi::VpiSession` or call `copy_signals(&mut [W4])` for 100% safe (`#![forbid(unsafe_code)]`) signal/memory introspection. Re-export with `--vpi` or `--cosim` to also generate opt-in FFI crates.
            """;
        string cosimReadme = enableCosim
            ? $"""

            ### Native C++ Cosimulation (`cosim_ffi/`)
            Build the companion `{crateName}_cosim` crate (`cargo build --release --workspace`) to load `velosim_cosim.h` C++ mock models (e.g., `libvelosim_dram.so`) via `CosimSession` with static-slab guard canaries, tracked leak-checking allocation, flat `W4` pin transport, listeners, and atomic snapshots while keeping the core crate strictly `#![forbid(unsafe_code)]`.
            """
            : "";
        await File.WriteAllTextAsync(Path.Combine(directory, "README.md"), $"""
            # VeloSim Rust model SDK (V{top})

            Zero-dependency, `#![forbid(unsafe_code)]` Rust 2021 crate targeting VeloSim's register-resident {(stateMode == RtlStateMode.TwoState ? "2-state (W2)" : "4-state (W64)")} engine.
            Build with:
            cargo build --release{(members.Count > 0 ? " --workspace" : "")}
            {vpiReadme}{cosimReadme}
            """, token).ConfigureAwait(false);
        var inputs = inputPaths.Select(p => ArtifactMetadata.Fingerprint(Path.Combine(directory, p))).ToArray();
        string manifest = Path.Combine(directory, "external-model.json");
        var names = design.RustPortNames();
        bool twoState = stateMode == RtlStateMode.TwoState;
        string semantics = $"rust; {(twoState ? "two-state" : "four-state")}; {(enableVpi ? "vpi; " : "")}{(enableCosim ? "cosim; " : "")}{(design.Timed ? "bounded explicit-time processes; active/inactive/NBA; serial; explicit eval" : design.CombinationalOnly ? "clockless acyclic settling; serial; explicit eval" : "bounded input-edge processes; serial; explicit eval")}";
        var contract = new ExternalManifestContract("velosim.external.model.v2", 2, 64, top, "V" + top, semantics,
            design.Signals.Where(s => s.Direction != "internal").Select(s => new ExternalPortContract(s.Name, s.Width, s.Signed, twoState || s.TwoState, s.Direction, names[s.Name])).ToArray(),
            inputs.Select(input => new ExternalInputContract(Path.GetRelativePath(directory, input.Path).Replace('\\', '/'), input.Sha256)).ToArray());
        await File.WriteAllBytesAsync(manifest, JsonSerializer.SerializeToUtf8Bytes(contract, ManifestJsonContext.Default.ExternalManifestContract), token).ConfigureAwait(false);
        return manifest;
    }

    private static async Task<string> ExportCSharpSimdAsync(RtlDesign design, string json, string top, string directory, RtlStateMode stateMode, int lanes, CancellationToken token)
    {
        string modelCs = design.EmitCSharpSimdModel(top, lanes, stateMode);
        string runtimeCs = RtlDesign.EmitCSharpSimdRuntime(lanes);
        Directory.CreateDirectory(directory);
        string modelFile = "V" + top + ".cs";
        string csprojFile = "V" + top + ".csproj";
        await File.WriteAllTextAsync(Path.Combine(directory, modelFile), modelCs, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "VeloSimSimdRuntime.cs"), runtimeCs, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, csprojFile), """
            <Project Sdk="Microsoft.NET.Sdk">
              <PropertyGroup>
                <TargetFramework>net11.0</TargetFramework>
                <ImplicitUsings>disable</ImplicitUsings>
                <Nullable>enable</Nullable>
                <LangVersion>15.0</LangVersion>
                <AnalysisLevel>11.0</AnalysisLevel>
                <Deterministic>true</Deterministic>
                <OptimizationPreference>Speed</OptimizationPreference>
              </PropertyGroup>
            </Project>
            """, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "design.rtl.json"), json, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "README.md"), $"""
            # VeloSim C# Lockstep SIMD SDK (V{top}, {lanes} lanes)

            Zero-dependency, 100% safe .NET 11 library running {lanes} independent instances in lockstep using `Vector{(lanes == 8 ? 512 : 256)}<ulong>` ({(stateMode == RtlStateMode.TwoState ? "2-state" : "4-state W4")}).
            Build with: `dotnet build {csprojFile} -c Release`
            """, token).ConfigureAwait(false);
        string[] inputPaths = [modelFile, "VeloSimSimdRuntime.cs", csprojFile, "design.rtl.json", "README.md"];
        var inputs = inputPaths.Select(p => ArtifactMetadata.Fingerprint(Path.Combine(directory, p))).ToArray();
        string manifest = Path.Combine(directory, "external-model.json");
        var names = design.CSharpPortNames();
        bool twoState = stateMode == RtlStateMode.TwoState;
        string semantics = $"csharp; simd-lanes={lanes}; {(twoState ? "two-state" : "four-state")}; {(design.CombinationalOnly ? "clockless acyclic settling; lockstep-simd; explicit eval" : "bounded input-edge processes; lockstep-simd; explicit eval")}";
        var contract = new ExternalManifestContract("velosim.external.model.v2", 2, 64, top, "V" + top, semantics,
            design.Signals.Where(s => s.Direction != "internal").Select(s => new ExternalPortContract(s.Name, s.Width, s.Signed, twoState || s.TwoState, s.Direction, names[s.Name])).ToArray(),
            inputs.Select(input => new ExternalInputContract(Path.GetRelativePath(directory, input.Path).Replace('\\', '/'), input.Sha256)).ToArray());
        await File.WriteAllBytesAsync(manifest, JsonSerializer.SerializeToUtf8Bytes(contract, ManifestJsonContext.Default.ExternalManifestContract), token).ConfigureAwait(false);
        return manifest;
    }

    private static async Task<string> ExportRustSimdAsync(RtlDesign design, string json, string top, string directory, RtlStateMode stateMode, int lanes, CancellationToken token)
    {
        string libRs = design.EmitRustSimdModel(top, lanes, stateMode);
        string runtimeRs = RtlDesign.EmitRustSimdRuntime(lanes);
        Directory.CreateDirectory(Path.Combine(directory, "src"));
        await File.WriteAllTextAsync(Path.Combine(directory, "src", "lib.rs"), libRs, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "src", "simd_runtime.rs"), runtimeRs, token).ConfigureAwait(false);
        string crateName = "velosim_" + top.ToLowerInvariant();
        await File.WriteAllTextAsync(Path.Combine(directory, "Cargo.toml"), $"""
            [package]
            name = "{crateName}"
            version = "0.1.0"
            edition = "2021"

            [profile.release]
            opt-level = 3
            codegen-units = 1
            """, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "design.rtl.json"), json, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "README.md"), $"""
            # VeloSim Rust Lockstep SIMD SDK (V{top}, {lanes} lanes)

            Zero-dependency, `#![forbid(unsafe_code)]` Rust 2021 crate running {lanes} independent instances in lockstep ({(stateMode == RtlStateMode.TwoState ? "2-state" : "4-state W4")}).
            Build with: `cargo build --release`
            """, token).ConfigureAwait(false);
        string[] inputPaths = ["Cargo.toml", "src/lib.rs", "src/simd_runtime.rs", "design.rtl.json", "README.md"];
        var inputs = inputPaths.Select(p => ArtifactMetadata.Fingerprint(Path.Combine(directory, p))).ToArray();
        string manifest = Path.Combine(directory, "external-model.json");
        var names = design.RustPortNames();
        bool twoState = stateMode == RtlStateMode.TwoState;
        string semantics = $"rust; simd-lanes={lanes}; {(twoState ? "two-state" : "four-state")}; {(design.CombinationalOnly ? "clockless acyclic settling; lockstep-simd; explicit eval" : "bounded input-edge processes; lockstep-simd; explicit eval")}";
        var contract = new ExternalManifestContract("velosim.external.model.v2", 2, 64, top, "V" + top, semantics,
            design.Signals.Where(s => s.Direction != "internal").Select(s => new ExternalPortContract(s.Name, s.Width, s.Signed, twoState || s.TwoState, s.Direction, names[s.Name])).ToArray(),
            inputs.Select(input => new ExternalInputContract(Path.GetRelativePath(directory, input.Path).Replace('\\', '/'), input.Sha256)).ToArray());
        await File.WriteAllBytesAsync(manifest, JsonSerializer.SerializeToUtf8Bytes(contract, ManifestJsonContext.Default.ExternalManifestContract), token).ConfigureAwait(false);
        return manifest;
    }

    private static async Task<string> ExportCppSimdAsync(RtlDesign design, string json, string top, string directory, RtlStateMode stateMode, int lanes, CancellationToken token)
    {
        string header = design.EmitCppSimdModelHeader(top, lanes, stateMode);
        string runtime = RtlDesign.EmitCppSimdRuntimeHeader(lanes);
        Directory.CreateDirectory(directory);
        string modelFile = "V" + top + ".h";
        await File.WriteAllTextAsync(Path.Combine(directory, modelFile), header, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "simd_runtime.h"), runtime, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "design.rtl.json"), json, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "CMakeLists.txt"), $$"""
            cmake_minimum_required(VERSION 3.25)
            project(VeloSimSimdExternal LANGUAGES CXX)
            {{CMakeCpp26StandardBlock}}
            add_library(velosim_simd INTERFACE)
            target_include_directories(velosim_simd INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
            if(DEFINED VELOSIM_HOST_SOURCE)
              add_executable(velosim_host ${VELOSIM_HOST_SOURCE})
              target_link_libraries(velosim_host PRIVATE velosim_simd)
            endif()
            """, token).ConfigureAwait(false);
        await File.WriteAllTextAsync(Path.Combine(directory, "README.md"), $"""
            # VeloSim C++26 std::simd Lockstep SIMD SDK (V{top}, {lanes} lanes)

            Header-only C++26 SDK running {lanes} independent instances in lockstep using `std::simd::vec<uint64_t, {lanes}>` (with automatic `std::experimental::simd` and aligned array fallbacks; {(stateMode == RtlStateMode.TwoState ? "2-state" : "4-state W4")}).
            Include `{modelFile}` in your C++26 host and compile with `-std=c++26 -O3`.
            """, token).ConfigureAwait(false);
        string[] inputPaths = [modelFile, "simd_runtime.h", "design.rtl.json", "CMakeLists.txt", "README.md"];
        var inputs = inputPaths.Select(p => ArtifactMetadata.Fingerprint(Path.Combine(directory, p))).ToArray();
        string manifest = Path.Combine(directory, "external-model.json");
        var names = design.ExternalPortNames();
        bool twoState = stateMode == RtlStateMode.TwoState;
        string semantics = $"cpp; simd-lanes={lanes}; {(twoState ? "two-state" : "four-state")}; {(design.CombinationalOnly ? "clockless acyclic settling; lockstep-simd; explicit eval" : "bounded input-edge processes; lockstep-simd; explicit eval")}";
        var contract = new ExternalManifestContract("velosim.external.model.v2", 2, 64, top, "V" + top, semantics,
            design.Signals.Where(s => s.Direction != "internal").Select(s => new ExternalPortContract(s.Name, s.Width, s.Signed, twoState || s.TwoState, s.Direction, names[s.Name])).ToArray(),
            inputs.Select(input => new ExternalInputContract(Path.GetRelativePath(directory, input.Path).Replace('\\', '/'), input.Sha256)).ToArray());
        await File.WriteAllBytesAsync(manifest, JsonSerializer.SerializeToUtf8Bytes(contract, ManifestJsonContext.Default.ExternalManifestContract), token).ConfigureAwait(false);
        return manifest;
    }
}
