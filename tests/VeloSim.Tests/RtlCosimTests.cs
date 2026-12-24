using System.Diagnostics;
using System.Text.Json;
using NUnit.Framework;

namespace VeloSim.Tests;

public sealed class RtlCosimTests
{
    private const string DramControllerIr = """
        {
          "format": "velosim.rtl.v1",
          "signals": [
            {"name": "clk",            "width": 1,  "direction": "input",    "two_state": true},
            {"name": "rst_n",          "width": 1,  "direction": "input",    "two_state": true},
            {"name": "dram_req_ready", "width": 1,  "direction": "input"},
            {"name": "dram_rvalid",    "width": 1,  "direction": "input"},
            {"name": "dram_rdata",     "width": 32, "direction": "input"},
            {"name": "dram_req_valid", "width": 1,  "direction": "output",   "two_state": true},
            {"name": "dram_we",        "width": 1,  "direction": "output",   "two_state": true},
            {"name": "dram_addr",      "width": 32, "direction": "output",   "two_state": true},
            {"name": "dram_wdata",     "width": 32, "direction": "output",   "two_state": true},
            {"name": "dram_wstrb",     "width": 4,  "direction": "output",   "two_state": true},
            {"name": "digest",         "width": 32, "direction": "output",   "two_state": true},
            {"name": "reads_seen",     "width": 8,  "direction": "output",   "two_state": true},
            {"name": "done",           "width": 1,  "direction": "output",   "two_state": true},
            {"name": "state",          "width": 3,  "direction": "internal", "two_state": true},
            {"name": "idx",            "width": 5,  "direction": "internal", "two_state": true}
          ],
          "memories": [
            {"name": "scratch", "width": 32, "depth": 8, "two_state": true}
          ],
          "continuous": [
            {"target": {"kind": "ref", "name": "done"}, "value": {"kind": "eq", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "100"}]}}
          ],
          "clock": "clk",
          "body": {
            "kind": "process",
            "events": [{"signal": "clk", "edge": "posedge"}],
            "body": {
              "kind": "if",
              "condition": {"kind": "not", "args": [{"kind": "ref", "name": "rst_n"}]},
              "then": {
                "kind": "block",
                "items": [
                  {"kind": "nba", "target": {"kind": "ref", "name": "state"},          "value": {"kind": "const", "bits": "000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "idx"},            "value": {"kind": "const", "bits": "00000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "digest"},         "value": {"kind": "const", "bits": "00010011010101110010010001101000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "reads_seen"},     "value": {"kind": "const", "bits": "00000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dram_req_valid"}, "value": {"kind": "const", "bits": "0"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dram_we"},        "value": {"kind": "const", "bits": "0"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dram_addr"},      "value": {"kind": "const", "bits": "00000000000000000000000000000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dram_wdata"},     "value": {"kind": "const", "bits": "00000000000000000000000000000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dram_wstrb"},     "value": {"kind": "const", "bits": "1111"}}
                ]
              },
              "else": {
                "kind": "block",
                "items": [
                  {
                    "kind": "if",
                    "condition": {"kind": "ref", "name": "dram_rvalid"},
                    "then": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "digest"}, "value": {"kind": "add", "args": [{"kind": "bitxor", "args": [{"kind": "ref", "name": "digest"}, {"kind": "ref", "name": "dram_rdata"}]}, {"kind": "const", "bits": "10011110001101110111100110111001"}]}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "reads_seen"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "reads_seen"}, {"kind": "const", "bits": "00000001"}]}},
                        {"kind": "nba", "target": {"kind": "index", "name": "scratch", "index": {"kind": "bitand", "args": [{"kind": "ref", "name": "reads_seen"}, {"kind": "const", "bits": "00000111"}]}}, "value": {"kind": "ref", "name": "dram_rdata"}}
                      ]
                    },
                    "else": {"kind": "block", "items": []}
                  },
                  {
                    "kind": "if",
                    "condition": {"kind": "eq", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "000"}]},
                    "then": {
                      "kind": "if",
                      "condition": {"kind": "ref", "name": "dram_req_ready"},
                      "then": {
                        "kind": "block",
                        "items": [
                          {"kind": "nba", "target": {"kind": "ref", "name": "dram_req_valid"}, "value": {"kind": "const", "bits": "1"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "dram_we"},        "value": {"kind": "const", "bits": "1"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "dram_addr"},      "value": {"kind": "add", "args": [{"kind": "shl", "args": [{"kind": "concat", "args": [{"kind": "const", "bits": "000000000000000000000000000"}, {"kind": "ref", "name": "idx"}]}, {"kind": "const", "bits": "00000000000000000000000000000110"}]}, {"kind": "concat", "args": [{"kind": "const", "bits": "000000000000000000000000000"}, {"kind": "ref", "name": "idx"}]}]}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "dram_wdata"},     "value": {"kind": "bitor", "args": [{"kind": "const", "bits": "10100101000000000000000000000000"}, {"kind": "mul", "args": [{"kind": "concat", "args": [{"kind": "const", "bits": "000000000000000000000000000"}, {"kind": "ref", "name": "idx"}]}, {"kind": "const", "bits": "00000000000000010000000100000001"}]}]}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "dram_wstrb"},     "value": {"kind": "const", "bits": "1111"}},
                          {
                            "kind": "if",
                            "condition": {"kind": "eq", "args": [{"kind": "ref", "name": "idx"}, {"kind": "const", "bits": "01111"}]},
                            "then": {"kind": "block", "items": [
                              {"kind": "nba", "target": {"kind": "ref", "name": "state"}, "value": {"kind": "const", "bits": "001"}},
                              {"kind": "nba", "target": {"kind": "ref", "name": "idx"},   "value": {"kind": "const", "bits": "00000"}}
                            ]},
                            "else": {"kind": "nba", "target": {"kind": "ref", "name": "idx"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "idx"}, {"kind": "const", "bits": "00001"}]}}
                          }
                        ]
                      },
                      "else": {"kind": "block", "items": []}
                    },
                    "else": {
                      "kind": "if",
                      "condition": {"kind": "eq", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "001"}]},
                      "then": {
                        "kind": "if",
                        "condition": {"kind": "ref", "name": "dram_req_ready"},
                        "then": {
                          "kind": "block",
                          "items": [
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_req_valid"}, "value": {"kind": "const", "bits": "1"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_we"},        "value": {"kind": "const", "bits": "1"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_addr"},      "value": {"kind": "const", "bits": "00000000000000000000000000000000"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_wdata"},     "value": {"kind": "const", "bits": "00000000000000000000000011101110"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_wstrb"},     "value": {"kind": "const", "bits": "0001"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "state"},          "value": {"kind": "const", "bits": "010"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "idx"},            "value": {"kind": "const", "bits": "00000"}}
                          ]
                        },
                        "else": {"kind": "block", "items": []}
                      },
                      "else": {
                        "kind": "if",
                        "condition": {"kind": "eq", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "010"}]},
                        "then": {
                          "kind": "if",
                          "condition": {"kind": "ref", "name": "dram_req_ready"},
                          "then": {
                            "kind": "block",
                            "items": [
                              {"kind": "nba", "target": {"kind": "ref", "name": "dram_req_valid"}, "value": {"kind": "const", "bits": "1"}},
                              {"kind": "nba", "target": {"kind": "ref", "name": "dram_we"},        "value": {"kind": "const", "bits": "0"}},
                              {"kind": "nba", "target": {"kind": "ref", "name": "dram_addr"},      "value": {"kind": "add", "args": [{"kind": "shl", "args": [{"kind": "concat", "args": [{"kind": "const", "bits": "000000000000000000000000000"}, {"kind": "ref", "name": "idx"}]}, {"kind": "const", "bits": "00000000000000000000000000000110"}]}, {"kind": "concat", "args": [{"kind": "const", "bits": "000000000000000000000000000"}, {"kind": "ref", "name": "idx"}]}]}},
                              {"kind": "nba", "target": {"kind": "ref", "name": "dram_wdata"},     "value": {"kind": "const", "bits": "00000000000000000000000000000000"}},
                              {"kind": "nba", "target": {"kind": "ref", "name": "dram_wstrb"},     "value": {"kind": "const", "bits": "1111"}},
                              {
                                "kind": "if",
                                "condition": {"kind": "eq", "args": [{"kind": "ref", "name": "idx"}, {"kind": "const", "bits": "01111"}]},
                                "then": {"kind": "nba", "target": {"kind": "ref", "name": "state"}, "value": {"kind": "const", "bits": "011"}},
                                "else": {"kind": "nba", "target": {"kind": "ref", "name": "idx"},   "value": {"kind": "add", "args": [{"kind": "ref", "name": "idx"}, {"kind": "const", "bits": "00001"}]}}
                              }
                            ]
                          },
                          "else": {"kind": "block", "items": []}
                        },
                        "else": {
                          "kind": "block",
                          "items": [
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_req_valid"}, "value": {"kind": "const", "bits": "0"}},
                            {"kind": "nba", "target": {"kind": "ref", "name": "dram_we"},        "value": {"kind": "const", "bits": "0"}},
                            {
                              "kind": "if",
                              "condition": {"kind": "eq", "args": [{"kind": "ref", "name": "reads_seen"}, {"kind": "const", "bits": "00010000"}]},
                              "then": {"kind": "nba", "target": {"kind": "ref", "name": "state"}, "value": {"kind": "const", "bits": "100"}},
                              "else": {"kind": "block", "items": []}
                            }
                          ]
                        }
                      }
                    }
                  }
                ]
              }
            }
          }
        }
        """;

    [Test]
    public async Task CrossTargetStaticDramCosimMatchesBitForBitAcrossCppRustAndCSharp()
    {
        string repoRoot = FindRepoRoot();
        string root = Path.Combine(Path.GetTempPath(), "velosim-cosim-xtarget-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            string irPath = Path.Combine(root, "dram_controller.rtl.json");
            await File.WriteAllTextAsync(irPath, DramControllerIr);

            // Compile the single shared C++20 StaticDram plugin (.so/.dylib) used by ALL THREE targets!
            string ext = SharedLibraryExtension;
            string dramLib = Path.Combine(root, "libvelosim_dram" + ext);
            var (dCode, dOut, dErr) = await RunAsync(CxxCompiler, [
                "-std=c++20", "-O2", "-shared", .. PositionIndependent,
                $"-I{Path.Combine(repoRoot, "native", "cosim")}",
                Path.Combine(repoRoot, "native", "cosim", "models", "static_dram_plugin.cpp"),
                "-o", dramLib
            ], root);
            Assert.That(dCode, Is.Zero, dErr + "\n" + dOut);

            // 1. Export & run C++ target with --cosim
            string cppSdk = Path.Combine(root, "cpp-sdk");
            string cppBuild = Path.Combine(root, "cpp-build");
            var err = new StringWriter();
            Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", cppSdk, "--target", "cpp", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());
            string cppHost = Path.Combine(repoRoot, "examples", "cosim_dram_main.cpp");
            var (cCfg, cCfgOut, cCfgErr) = await RunAsync("cmake", ["-S", cppSdk, "-B", cppBuild, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", $"-DVELOSIM_HOST_SOURCE={cppHost.Replace('\\', '/')}", .. CMakeCompiler], root);
            Assert.That(cCfg, Is.Zero, cCfgErr + "\n" + cCfgOut);
            var (cBld, cBldOut, cBldErr) = await RunAsync("cmake", ["--build", cppBuild, "--parallel", "4"], root);
            Assert.That(cBld, Is.Zero, cBldErr + "\n" + cBldOut);
            var (cppRun, cppOut, cppErr) = await RunAsync(Path.Combine(cppBuild, "velosim_host"), [dramLib], root);
            Assert.That(cppRun, Is.Zero, cppErr + "\n" + cppOut);
            string cppLine = cppOut.Trim();
            Assert.That(cppLine, Does.StartWith("COSIM_DRAM_PASS "));
            Assert.That(cppLine, Does.Contain("reads=16 "));
            Assert.That(cppLine, Does.Contain("word0=0xa50000ee"));

            // 2. Export & run C# target with --cosim (core model remains 100% zero-unsafe!)
            string csSdk = Path.Combine(root, "cs-sdk");
            string csHost = Path.Combine(root, "cs-host");
            err = new StringWriter();
            Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", csSdk, "--target", "csharp", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());
            Assert.That(await File.ReadAllTextAsync(Path.Combine(csSdk, "Vdram_controller.cs")), Does.Not.Contain("unsafe "));
            Assert.That(await File.ReadAllTextAsync(Path.Combine(csSdk, "VeloSimRuntime.cs")), Does.Not.Contain("unsafe "));

            Directory.CreateDirectory(csHost);
            await File.WriteAllTextAsync(Path.Combine(csHost, "Host.csproj"), $"""
                <Project Sdk="Microsoft.NET.Sdk">
                  <PropertyGroup>
                    <OutputType>Exe</OutputType>
                    <TargetFramework>net11.0</TargetFramework>
                    <Nullable>enable</Nullable>
                    <LangVersion>15.0</LangVersion>
                    <AnalysisLevel>11.0</AnalysisLevel>
                    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
                  </PropertyGroup>
                  <ItemGroup>
                    <ProjectReference Include="{Path.Combine(csSdk, "Vdram_controller.csproj")}" />
                    <ProjectReference Include="{Path.Combine(csSdk, "cosim_ffi", "Vdram_controller.CosimFfi.csproj")}" />
                  </ItemGroup>
                </Project>
                """);
            await File.WriteAllTextAsync(Path.Combine(csHost, "Program.cs"), $$"""
                using System;
                using VeloSim.Generated;
                using VeloSim.Generated.CosimFfi;

                var dut = new Vdram_controller();
                using var sim = new CosimSession<Vdram_controller>(dut);
                var dram = sim.AttachPlugin("dram0", {{JsonSerializer.Serialize(dramLib)}}, "dram_",
                    "read_latency=2;row_miss_penalty=2;strict_oob=1;check_unknown=1",
                    new CosimOptions { AllowHeap = false, CheckCanariesEachStep = true });

                ulong doneTime = 0;
                sim.OnValueChange("done", ev => { if (ev.Value.A == 1UL) doneTime = ev.Time; });

                dut.rst_n = 0; dut.clk = 0; sim.Eval();
                for (int i = 0; i < 2; ++i) { sim.TimeInc(5); dut.clk = 1; sim.Eval(); sim.TimeInc(5); dut.clk = 0; sim.Eval(); }
                dut.rst_n = 1;

                // Take an atomic DUT+DRAM snapshot mid-run, finish, then restore & replay to prove bit-exact determinism!
                CosimSnapshot<Vdram_controller>? midSnap = null;
                int cycles = 0;
                while (dut.done == 0UL && cycles < 200) {
                    if (cycles == 20) midSnap = sim.Snapshot();
                    sim.TimeInc(5); dut.clk = 1; sim.Eval();
                    sim.TimeInc(5); dut.clk = 0; sim.Eval();
                    ++cycles;
                }
                ulong firstDigest = dut.digest;
                ulong word0 = dram.ReadMem(0).A;

                // Zero-VPI bulk internal signal & memory inspection
                Span<W4> bulk = stackalloc W4[dut.SignalCount];
                sim.CopySignals(bulk);
                int stateId = dut.SignalByName("state");
                if (bulk[stateId].A != 4UL) throw new Exception("bulk internal state mismatch");
                Span<W4> memSlice = stackalloc W4[4];
                sim.CopyMemorySlice(0, 0, memSlice);
                if (memSlice[0].A != 0xA50000EEUL && memSlice[0].A == 0UL) throw new Exception("memory slice empty");

                // Replay from mid-run snapshot
                sim.Restore(midSnap!);
                int replayCycles = 20;
                while (dut.done == 0UL && replayCycles < 200) {
                    sim.TimeInc(5); dut.clk = 1; sim.Eval();
                    sim.TimeInc(5); dut.clk = 0; sim.Eval();
                    ++replayCycles;
                }
                if (dut.digest != firstDigest || replayCycles != cycles) throw new Exception("snapshot replay mismatch");

                sim.Final();
                Console.WriteLine($"COSIM_DRAM_PASS cycles={cycles} reads={dut.reads_seen} digest=0x{firstDigest:x8} word0=0x{word0:x8} done_time={doneTime}");
                """);
            var (csBld, csBldOut, csBldErr) = await RunAsync("dotnet", ["build", csHost, "-c", "Release", "--disable-build-servers", "--nologo"], root);
            Assert.That(csBld, Is.Zero, csBldErr + "\n" + csBldOut);
            var (csRun, csOut, csErr) = await RunAsync("dotnet", [Path.Combine(csHost, "bin", "Release", "net11.0", "Host.dll")], root);
            Assert.That(csRun, Is.Zero, csErr + "\n" + csOut);
            string csLine = csOut.Trim();
            Assert.That(csLine, Is.EqualTo(cppLine), "C# cosim result must match C++ bit-for-bit!");

            // 3. Export & run Rust target with --cosim (core crate remains #![forbid(unsafe_code)]!)
            if (ToolExists("cargo"))
            {
                string rsSdk = Path.Combine(root, "rs-sdk");
                err = new StringWriter();
                Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", rsSdk, "--target", "rust", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());
                Assert.That(await File.ReadAllTextAsync(Path.Combine(rsSdk, "src", "lib.rs")), Does.Contain("#![forbid(unsafe_code)]"));

                Directory.CreateDirectory(Path.Combine(rsSdk, "cosim_ffi", "tests"));
                await File.WriteAllTextAsync(Path.Combine(rsSdk, "cosim_ffi", "tests", "dram_cosim.rs"), $$"""
                    use std::cell::Cell;
                    use std::rc::Rc;
                    use velosim_dram_controller_cosim::{CosimOptions, CosimSession, Vdram_controller, W4};

                    #[test]
                    fn rust_cosim_dram_parity() {
                        let mut sim = CosimSession::new(Vdram_controller::new());
                        let dram_idx = sim.attach_plugin(
                            "dram0",
                            {{JsonSerializer.Serialize(dramLib)}},
                            "dram_",
                            "read_latency=2;row_miss_penalty=2;strict_oob=1;check_unknown=1",
                            CosimOptions { allow_heap: false, max_heap_bytes: 0, check_canaries_each_step: true },
                        ).expect("attach dram");

                        let done_time = Rc::new(Cell::new(0u64));
                        let dt = done_time.clone();
                        sim.on_value_change("done", move |_, _, t, v| {
                            if v.a == 1 { dt.set(t); }
                        }).unwrap();

                        sim.dut_mut().set_rst_n(0);
                        sim.dut_mut().set_clk(0);
                        sim.eval().unwrap();
                        for _ in 0..2 {
                            sim.time_inc(5); sim.dut_mut().set_clk(1); sim.eval().unwrap();
                            sim.time_inc(5); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                        }
                        sim.dut_mut().set_rst_n(1);

                        let mut mid_snap = None;
                        let mut cycles = 0;
                        while sim.dut().done() == 0 && cycles < 200 {
                            if cycles == 20 { mid_snap = Some(sim.snapshot().unwrap()); }
                            sim.time_inc(5); sim.dut_mut().set_clk(1); sim.eval().unwrap();
                            sim.time_inc(5); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                            cycles += 1;
                        }
                        let digest = sim.dut().digest();
                        let reads = sim.dut().reads_seen();
                        let word0 = sim.device(dram_idx).read_mem(0).unwrap().a;

                        // Zero-VPI bulk copy_signals check
                        let mut bulk = vec![W4::lit(0); 15];
                        sim.copy_signals(&mut bulk);
                        assert_eq!(bulk[13].a, 4);

                        // Replay from mid-run snapshot
                        sim.restore(mid_snap.as_ref().unwrap()).unwrap();
                        let mut replay_cycles = 20;
                        while sim.dut().done() == 0 && replay_cycles < 200 {
                            sim.time_inc(5); sim.dut_mut().set_clk(1); sim.eval().unwrap();
                            sim.time_inc(5); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                            replay_cycles += 1;
                        }
                        assert_eq!(sim.dut().digest(), digest);
                        assert_eq!(replay_cycles, cycles);

                        sim.final_session().unwrap();
                        println!("COSIM_DRAM_PASS cycles={} reads={} digest=0x{:08x} word0=0x{:08x} done_time={}",
                            cycles, reads, digest, word0, done_time.get());
                    }
                    """);
                var (rsRun, rsOut, rsErr) = await RunAsync("cargo", ["test", "--release", "-p", "velosim_dram_controller_cosim", "--", "--nocapture"], rsSdk);
                Assert.That(rsRun, Is.Zero, rsErr + "\n" + rsOut);
                Assert.That(rsOut, Does.Contain(cppLine), "Rust cosim result must match C++ and C# bit-for-bit!");
            }
        }
        finally
        {
            try { Directory.Delete(root, recursive: true); } catch { }
        }
    }

    [TestCase(false)]
    [TestCase(true)]
    public async Task CSharpZeroVpiInternalInspectionAndSafeObserverHostWorksWithoutUnsafe(bool twoState)
    {
        string root = Path.Combine(Path.GetTempPath(), "velosim-cs-zerovpi-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            string irPath = Path.Combine(root, "dram_controller.rtl.json");
            string sdkDir = Path.Combine(root, "sdk");
            string hostDir = Path.Combine(root, "host");
            await File.WriteAllTextAsync(irPath, DramControllerIr);

            string[] cli = twoState
                ? ["rtl-export", irPath, "--top", "dram_controller", "--output-dir", sdkDir, "--target", "csharp", "--two-state"]
                : ["rtl-export", irPath, "--top", "dram_controller", "--output-dir", sdkDir, "--target", "csharp"];
            var err = new StringWriter();
            Assert.That(await ToolCli.RunAsync(cli, new StringWriter(), err), Is.Zero, err.ToString());

            // Strictly zero unsafe blocks in core generated SDK!
            Assert.That(await File.ReadAllTextAsync(Path.Combine(sdkDir, "Vdram_controller.cs")), Does.Not.Contain("unsafe "));
            Assert.That(await File.ReadAllTextAsync(Path.Combine(sdkDir, "VeloSimRuntime.cs")), Does.Not.Contain("unsafe "));

            Directory.CreateDirectory(hostDir);
            await File.WriteAllTextAsync(Path.Combine(hostDir, "Host.csproj"), $"""
                <Project Sdk="Microsoft.NET.Sdk">
                  <PropertyGroup>
                    <OutputType>Exe</OutputType>
                    <TargetFramework>net11.0</TargetFramework>
                    <Nullable>enable</Nullable>
                    <LangVersion>15.0</LangVersion>
                    <AnalysisLevel>11.0</AnalysisLevel>
                    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
                  </PropertyGroup>
                  <ItemGroup>
                    <ProjectReference Include="{Path.Combine(sdkDir, "Vdram_controller.csproj")}" />
                  </ItemGroup>
                </Project>
                """);
            await File.WriteAllTextAsync(Path.Combine(hostDir, "Program.cs"), """
                using System;
                using VeloSim.Generated;

                var dut = new Vdram_controller();
                var obs = new SimObserverHost<Vdram_controller>(dut);

                int starts = 0, evals = 0, ends = 0, idxChanges = 0;
                obs.OnStart(_ => starts++);
                obs.OnEval((_, _) => evals++);
                obs.OnEnd(_ => ends++);
                obs.OnValueChange("idx", ev => idxChanges++);

                dut.rst_n = 0; dut.dram_req_ready = 1; dut.dram_rvalid = 0; dut.dram_rdata = 0;
                dut.clk = 0; obs.Eval();
                obs.TimeInc(5); dut.clk = 1; obs.Eval();
                obs.TimeInc(5); dut.clk = 0; obs.Eval();

                dut.rst_n = 1;
                for (int i = 0; i < 4; ++i) {
                    obs.TimeInc(5); dut.clk = 1; obs.Eval();
                    obs.TimeInc(5); dut.clk = 0; obs.Eval();
                }

                // Zero-VPI bulk read of ALL ports + internal registers in one Span<W4> copy (0 GC allocations)
                Span<W4> frame = stackalloc W4[dut.SignalCount];
                obs.CopySignals(frame);
                int idxId = dut.SignalByName("idx");
                int stateId = dut.SignalByName("state");
                if (frame[idxId].A != 4UL) throw new Exception("internal idx mismatch: " + frame[idxId].A);
                if (frame[stateId].A != 0UL) throw new Exception("internal state mismatch: " + frame[stateId].A);
                if (dut.GetSignalW4(idxId).A != 4UL) throw new Exception("GetSignalW4 mismatch");

                // Zero-VPI memory slice read
                dut.WriteMemory(0, 1, new W64(0xBEEFUL, 0UL, 0UL, 32));
                Span<W4> slice = stackalloc W4[2];
                obs.CopyMemorySlice(0, 0, slice);
                if (slice[1].A != 0xBEEFUL) throw new Exception("CopyMemorySlice mismatch");

                obs.Final();
                if (starts != 1 || ends != 1 || evals != 11 || idxChanges != 4)
                    throw new Exception($"listener counts wrong: s={starts} e={ends} ev={evals} idx={idxChanges}");
                Console.WriteLine("CS_ZEROVPI_INTERNAL_PASS");
                """);
            var (bCode, bOut, bErr) = await RunAsync("dotnet", ["build", hostDir, "-c", "Release", "--disable-build-servers", "--nologo"], root);
            Assert.That(bCode, Is.Zero, bErr + "\n" + bOut);
            var (rCode, rOut, rErr) = await RunAsync("dotnet", [Path.Combine(hostDir, "bin", "Release", "net11.0", "Host.dll")], root);
            Assert.That(rCode, Is.Zero, rErr + "\n" + rOut);
            Assert.That(rOut, Does.Contain("CS_ZEROVPI_INTERNAL_PASS"));
        }
        finally
        {
            try { Directory.Delete(root, recursive: true); } catch { }
        }
    }

    [Test]
    public async Task CSharpAndRustCosimFfiCatchLeaksCanaryOverrunsExceptionsAndOob()
    {
        string repoRoot = FindRepoRoot();
        string root = Path.Combine(Path.GetTempPath(), "velosim-cosim-faults-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            string ext = SharedLibraryExtension;
            string faultyLib = Path.Combine(root, "libvelosim_faulty_cosim" + ext);
            var (fCode, fOut, fErr) = await RunAsync(CxxCompiler, [
                "-std=c++20", "-O2", "-shared", .. PositionIndependent,
                $"-I{Path.Combine(repoRoot, "native", "cosim")}",
                Path.Combine(repoRoot, "tests", "native", "faulty_cosim_plugin.cpp"),
                "-o", faultyLib
            ], root);
            Assert.That(fCode, Is.Zero, fErr + "\n" + fOut);

            string irPath = Path.Combine(root, "dram_controller.rtl.json");
            await File.WriteAllTextAsync(irPath, DramControllerIr);

            // 1. C# CosimFfi fault catching verification
            string csSdk = Path.Combine(root, "cs-sdk");
            string csHost = Path.Combine(root, "cs-host");
            var err = new StringWriter();
            Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", csSdk, "--target", "csharp", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());

            Directory.CreateDirectory(csHost);
            await File.WriteAllTextAsync(Path.Combine(csHost, "Host.csproj"), $"""
                <Project Sdk="Microsoft.NET.Sdk">
                  <PropertyGroup>
                    <OutputType>Exe</OutputType>
                    <TargetFramework>net11.0</TargetFramework>
                    <Nullable>enable</Nullable>
                    <LangVersion>15.0</LangVersion>
                    <AnalysisLevel>11.0</AnalysisLevel>
                    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
                  </PropertyGroup>
                  <ItemGroup>
                    <ProjectReference Include="{Path.Combine(csSdk, "Vdram_controller.csproj")}" />
                    <ProjectReference Include="{Path.Combine(csSdk, "cosim_ffi", "Vdram_controller.CosimFfi.csproj")}" />
                  </ItemGroup>
                </Project>
                """);
            await File.WriteAllTextAsync(Path.Combine(csHost, "Program.cs"), $$"""
                using System;
                using VeloSim.Generated;
                using VeloSim.Generated.CosimFfi;

                string plugin = {{JsonSerializer.Serialize(faultyLib)}};

                static void Expect(CosimStatus expected, Action act) {
                    try { act(); throw new Exception($"Expected {expected} but succeeded"); }
                    catch (CosimFaultException ex) when (ex.Status == expected) { }
                }

                // 1. Strict static mode forbids heap
                Expect(CosimStatus.ErrHeapForbidden, () => { using var d = new GuardedCosimDevice("h", plugin, "mode=need_heap", new CosimOptions { AllowHeap = false }); });
                // 2. OOM ceiling
                Expect(CosimStatus.ErrOom, () => { using var d = new GuardedCosimDevice("o", plugin, "mode=oom", new CosimOptions { AllowHeap = true, MaxHeapBytes = 4096 }); });
                // 3. Deterministic memory leak detection on Close()
                Expect(CosimStatus.ErrMemoryLeak, () => { var d = new GuardedCosimDevice("l", plugin, "mode=leak", new CosimOptions { AllowHeap = true, MaxHeapBytes = 4096 }); d.Close(true); });
                // 4. Static slab overrun caught by guard canary
                Expect(CosimStatus.ErrCanaryCorrupted, () => {
                    using var d = new GuardedCosimDevice("c", plugin, "mode=overrun", new CosimOptions { AllowHeap = false, CheckCanariesEachStep = true });
                    Span<W4> inp = [new W4(1, 0)];
                    Span<W4> outp = [default];
                    d.Step(10, inp, outp);
                });
                // 5. C++ exception trapped across extern "C"
                Expect(CosimStatus.ErrException, () => {
                    using var d = new GuardedCosimDevice("e", plugin, "mode=exception", new CosimOptions { AllowHeap = false });
                    Span<W4> inp = [new W4(1, 0)];
                    Span<W4> outp = [default];
                    d.Step(20, inp, outp);
                });
                Console.WriteLine("CS_COSIM_FAULTS_CAUGHT_PASS");
                """);
            var (bCode, bOut, bErr) = await RunAsync("dotnet", ["build", csHost, "-c", "Release", "--disable-build-servers", "--nologo"], root);
            Assert.That(bCode, Is.Zero, bErr + "\n" + bOut);
            var (rCode, rOut, rErr) = await RunAsync("dotnet", [Path.Combine(csHost, "bin", "Release", "net11.0", "Host.dll")], root);
            Assert.That(rCode, Is.Zero, rErr + "\n" + rOut);
            Assert.That(rOut, Does.Contain("CS_COSIM_FAULTS_CAUGHT_PASS"));

            // 2. Rust CosimFfi fault catching verification
            if (ToolExists("cargo"))
            {
                string rsSdk = Path.Combine(root, "rs-sdk");
                err = new StringWriter();
                Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", rsSdk, "--target", "rust", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());
                Directory.CreateDirectory(Path.Combine(rsSdk, "cosim_ffi", "tests"));
                await File.WriteAllTextAsync(Path.Combine(rsSdk, "cosim_ffi", "tests", "faults.rs"), $$"""
                    use velosim_dram_controller_cosim::{CosimOptions, CosimStatus, GuardedCosimDevice, W4};

                    #[test]
                    fn rust_cosim_faults_caught() {
                        let plugin = {{JsonSerializer.Serialize(faultyLib)}};

                        let e1 = GuardedCosimDevice::open_plugin("h", plugin, "mode=need_heap", CosimOptions { allow_heap: false, ..Default::default() }).err().unwrap();
                        assert_eq!(e1.status, CosimStatus::ErrHeapForbidden);

                        let e2 = GuardedCosimDevice::open_plugin("o", plugin, "mode=oom", CosimOptions { allow_heap: true, max_heap_bytes: 4096, ..Default::default() }).err().unwrap();
                        assert_eq!(e2.status, CosimStatus::ErrOom);

                        let mut leak = GuardedCosimDevice::open_plugin("l", plugin, "mode=leak", CosimOptions { allow_heap: true, max_heap_bytes: 4096, ..Default::default() }).unwrap();
                        assert_eq!(leak.close().err().unwrap().status, CosimStatus::ErrMemoryLeak);

                        let mut over = GuardedCosimDevice::open_plugin("c", plugin, "mode=overrun", CosimOptions { allow_heap: false, check_canaries_each_step: true, ..Default::default() }).unwrap();
                        let mut out = [W4::lit(0)];
                        assert_eq!(over.step(10, &[W4::lit(1)], &mut out).err().unwrap().status, CosimStatus::ErrCanaryCorrupted);

                        let mut exc = GuardedCosimDevice::open_plugin("e", plugin, "mode=exception", CosimOptions { allow_heap: false, ..Default::default() }).unwrap();
                        assert_eq!(exc.step(20, &[W4::lit(1)], &mut out).err().unwrap().status, CosimStatus::ErrException);
                        exc.close().unwrap();
                    }
                    """);
                var (rsRun, rsOut, rsErr) = await RunAsync("cargo", ["test", "--release", "-p", "velosim_dram_controller_cosim"], rsSdk);
                Assert.That(rsRun, Is.Zero, rsErr + "\n" + rsOut);
            }
        }
        finally
        {
            try { Directory.Delete(root, recursive: true); } catch { }
        }
    }

    [Test]
    public async Task IsolatedWorkerProcessAndExpandedMockLibraryWorkAcrossCSharpAndRust()
    {
        string repoRoot = FindRepoRoot();
        string root = Path.Combine(Path.GetTempPath(), "velosim-cosim-iso-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            string ext = SharedLibraryExtension;
            string cosimInc = $"-I{Path.Combine(repoRoot, "native", "cosim")}";
            string dramLib = Path.Combine(root, "libvelosim_dram" + ext);
            string uartLib = Path.Combine(root, "libvelosim_uart" + ext);
            string spiLib = Path.Combine(root, "libvelosim_spi_flash" + ext);
            string axiLib = Path.Combine(root, "libvelosim_axi4lite" + ext);
            string faultyLib = Path.Combine(root, "libvelosim_faulty_cosim" + ext);
            string isoProxy = Path.Combine(root, "libvelosim_cosim_isolated" + ext);
            string workerExe = Path.Combine(root, "velosim_cosim_worker" + (OperatingSystem.IsWindows() ? ".exe" : ""));

            async Task BuildShared(string src, string dst, bool linkDl = false)
            {
                var args = new List<string> { "-std=c++20", "-O2", "-shared", cosimInc, src, "-o", dst };
                args.AddRange(PositionIndependent);
                if (linkDl && OperatingSystem.IsLinux()) args.Add("-ldl");
                var (c, o, e) = await RunAsync(CxxCompiler, [.. args], root);
                Assert.That(c, Is.Zero, e + "\n" + o);
            }

            await BuildShared(Path.Combine(repoRoot, "native", "cosim", "models", "static_dram_plugin.cpp"), dramLib);
            await BuildShared(Path.Combine(repoRoot, "native", "cosim", "models", "static_uart_plugin.cpp"), uartLib);
            await BuildShared(Path.Combine(repoRoot, "native", "cosim", "models", "static_spi_flash_plugin.cpp"), spiLib);
            await BuildShared(Path.Combine(repoRoot, "native", "cosim", "models", "static_axi4lite_slave_plugin.cpp"), axiLib);
            await BuildShared(Path.Combine(repoRoot, "tests", "native", "faulty_cosim_plugin.cpp"), faultyLib);
            await BuildShared(Path.Combine(repoRoot, "native", "cosim", "velosim_cosim_isolated_plugin.cpp"), isoProxy, linkDl: true);

            var workerArgs = new List<string> { "-std=c++20", "-O2", cosimInc, Path.Combine(repoRoot, "native", "cosim", "velosim_cosim_worker.cpp"), "-o", workerExe };
            if (OperatingSystem.IsLinux()) workerArgs.Add("-ldl");
            var (wCode, wOut, wErr) = await RunAsync(CxxCompiler, [.. workerArgs], root);
            Assert.That(wCode, Is.Zero, wErr + "\n" + wOut);

            string irPath = Path.Combine(root, "dram_controller.rtl.json");
            await File.WriteAllTextAsync(irPath, DramControllerIr);

            // 1. C# CosimFfi: isolated worker runs DRAM BIST + atomic snapshot/restore, survives SIGSEGV + hang, and exercises UART/SPI/AXI4-Lite!
            string csSdk = Path.Combine(root, "cs-sdk");
            string csHost = Path.Combine(root, "cs-host");
            var err = new StringWriter();
            Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", csSdk, "--target", "csharp", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());

            Directory.CreateDirectory(csHost);
            await File.WriteAllTextAsync(Path.Combine(csHost, "Host.csproj"), $"""
                <Project Sdk="Microsoft.NET.Sdk">
                  <PropertyGroup>
                    <OutputType>Exe</OutputType>
                    <TargetFramework>net11.0</TargetFramework>
                    <Nullable>enable</Nullable>
                    <LangVersion>15.0</LangVersion>
                    <AnalysisLevel>11.0</AnalysisLevel>
                    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
                  </PropertyGroup>
                  <ItemGroup>
                    <ProjectReference Include="{Path.Combine(csSdk, "Vdram_controller.csproj")}" />
                    <ProjectReference Include="{Path.Combine(csSdk, "cosim_ffi", "Vdram_controller.CosimFfi.csproj")}" />
                  </ItemGroup>
                </Project>
                """);
            await File.WriteAllTextAsync(Path.Combine(csHost, "Program.cs"), $$"""
                using System;
                using VeloSim.Generated;
                using VeloSim.Generated.CosimFfi;

                string dramLib = {{JsonSerializer.Serialize(dramLib)}};
                string uartLib = {{JsonSerializer.Serialize(uartLib)}};
                string spiLib = {{JsonSerializer.Serialize(spiLib)}};
                string axiLib = {{JsonSerializer.Serialize(axiLib)}};
                string faultyLib = {{JsonSerializer.Serialize(faultyLib)}};
                string isoProxy = {{JsonSerializer.Serialize(isoProxy)}};
                string workerExe = {{JsonSerializer.Serialize(workerExe)}};

                // A. Run in-process DRAM vs isolated-worker DRAM and verify bit-exact parity + snapshot replay!
                static (ulong Digest, ulong Word0, int Cycles) RunDram(bool isolated, string isoProxy, string workerExe, string dramLib) {
                    var dut = new Vdram_controller();
                    using var sim = new CosimSession<Vdram_controller>(dut);
                    var opts = new CosimOptions { AllowHeap = false, CheckCanariesEachStep = true };
                    var dram = isolated
                        ? sim.AttachIsolatedPlugin("dram0", isoProxy, workerExe, dramLib, "dram_", "read_latency=2;row_miss_penalty=2;strict_oob=1;check_unknown=1", opts, 2000)
                        : sim.AttachPlugin("dram0", dramLib, "dram_", "read_latency=2;row_miss_penalty=2;strict_oob=1;check_unknown=1", opts);
                    dut.rst_n = 0; dut.clk = 0; sim.Eval();
                    for (int i = 0; i < 2; ++i) { sim.TimeInc(5); dut.clk = 1; sim.Eval(); sim.TimeInc(5); dut.clk = 0; sim.Eval(); }
                    dut.rst_n = 1;
                    CosimSnapshot<Vdram_controller>? mid = null;
                    int c = 0;
                    while (dut.done == 0UL && c < 200) {
                        if (c == 18) mid = sim.Snapshot();
                        sim.TimeInc(5); dut.clk = 1; sim.Eval();
                        sim.TimeInc(5); dut.clk = 0; sim.Eval();
                        ++c;
                    }
                    ulong d1 = dut.digest;
                    ulong w0 = dram.ReadMem(0).A;
                    sim.Restore(mid!);
                    int rc = 18;
                    while (dut.done == 0UL && rc < 200) {
                        sim.TimeInc(5); dut.clk = 1; sim.Eval();
                        sim.TimeInc(5); dut.clk = 0; sim.Eval();
                        ++rc;
                    }
                    if (dut.digest != d1 || rc != c) throw new Exception("isolated snapshot replay mismatch");
                    sim.Final();
                    return (d1, w0, c);
                }

                var direct = RunDram(false, isoProxy, workerExe, dramLib);
                var isolated = RunDram(true, isoProxy, workerExe, dramLib);
                if (direct != isolated) throw new Exception($"isolated mismatch: {direct} vs {isolated}");

                // B. C# runtime survives a real SIGSEGV AND an infinite-loop hang inside isolated C++ workers!
                {
                    string cfgCrash = $"worker={workerExe}|plugin={faultyLib}|timeout_ms=1000|allow_heap=0|check_canaries=1|inner=mode=crash";
                    using var d = new GuardedCosimDevice("iso_crash", isoProxy, cfgCrash, new CosimOptions { AllowHeap = false });
                    bool caught = false;
                    try { d.Step(777, [new W4(1, 0)], [default]); }
                    catch (CosimFaultException ex) when (ex.Status == CosimStatus.ErrCrash) { caught = true; }
                    if (!caught) throw new Exception("C# isolated worker failed to trap SIGSEGV");
                }
                {
                    string cfgHang = $"worker={workerExe}|plugin={faultyLib}|timeout_ms=150|allow_heap=0|check_canaries=1|inner=mode=hang";
                    using var d = new GuardedCosimDevice("iso_hang", isoProxy, cfgHang, new CosimOptions { AllowHeap = false });
                    bool caught = false;
                    try { d.Step(888, [new W4(1, 0)], [default]); }
                    catch (CosimFaultException ex) when (ex.Status == CosimStatus.ErrCrash && ex.Message.Contains("timed out")) { caught = true; }
                    if (!caught) throw new Exception("C# isolated worker failed to trap infinite loop timeout");
                }

                // C. Smoke-test UART, SPI Flash, and AXI4-Lite plugins directly from C# in strict static mode!
                using (var uart = new GuardedCosimDevice("u0", uartLib, "loopback=1;latency=1", new CosimOptions { AllowHeap = false, CheckCanariesEachStep = true })) {
                    if (uart.InputPorts.Count != 5 || uart.OutputPorts.Count != 5) throw new Exception("UART port count");
                    uart.Close(true);
                }
                using (var spi = new GuardedCosimDevice("s0", spiLib, "jedec_id=0xEF4015", new CosimOptions { AllowHeap = false, CheckCanariesEachStep = true })) {
                    spi.WriteMem(0x20, new W4(0xAB, 0));
                    if (spi.ReadMem(0x20).A != 0xABUL) throw new Exception("SPI backdoor");
                    spi.Close(true);
                }
                using (var axi = new GuardedCosimDevice("a0", axiLib, "read_wait=1;write_wait=1", new CosimOptions { AllowHeap = false, CheckCanariesEachStep = true })) {
                    axi.WriteMem(3, new W4(0xCAFE1234UL, 0));
                    if (axi.ReadMem(3).A != 0xCAFE1234UL) throw new Exception("AXI backdoor");
                    axi.Close(true);
                }
                Console.WriteLine($"CS_ISOLATED_AND_MOCKS_PASS digest=0x{isolated.Digest:x8}");
                """);
            var (bCode, bOut, bErr) = await RunAsync("dotnet", ["build", csHost, "-c", "Release", "--disable-build-servers", "--nologo"], root);
            Assert.That(bCode, Is.Zero, bErr + "\n" + bOut);
            var (rCode, rOut, rErr) = await RunAsync("dotnet", [Path.Combine(csHost, "bin", "Release", "net11.0", "Host.dll")], root);
            Assert.That(rCode, Is.Zero, rErr + "\n" + rOut);
            Assert.That(rOut, Does.Contain("CS_ISOLATED_AND_MOCKS_PASS"));

            // 2. Rust CosimFfi: isolated worker runs DRAM + survives SIGSEGV and hang!
            if (ToolExists("cargo"))
            {
                string rsSdk = Path.Combine(root, "rs-sdk");
                err = new StringWriter();
                Assert.That(await ToolCli.RunAsync(["rtl-export", irPath, "--top", "dram_controller", "--output-dir", rsSdk, "--target", "rust", "--cosim"], new StringWriter(), err), Is.Zero, err.ToString());
                Directory.CreateDirectory(Path.Combine(rsSdk, "cosim_ffi", "tests"));
                await File.WriteAllTextAsync(Path.Combine(rsSdk, "cosim_ffi", "tests", "isolated_worker.rs"), $$"""
                    use velosim_dram_controller_cosim::{CosimOptions, CosimSession, CosimStatus, GuardedCosimDevice, Vdram_controller, W4};

                    #[test]
                    fn rust_isolated_worker_dram_crash_and_hang() {
                        let dram = {{JsonSerializer.Serialize(dramLib)}};
                        let faulty = {{JsonSerializer.Serialize(faultyLib)}};
                        let proxy = {{JsonSerializer.Serialize(isoProxy)}};
                        let worker = {{JsonSerializer.Serialize(workerExe)}};

                        // Isolated DRAM run + snapshot/restore
                        let mut sim = CosimSession::new(Vdram_controller::new());
                        let didx = sim.attach_isolated_plugin(
                            "dram0", proxy, worker, dram, "dram_",
                            "read_latency=2;row_miss_penalty=2;strict_oob=1;check_unknown=1",
                            CosimOptions { allow_heap: false, max_heap_bytes: 0, check_canaries_each_step: true },
                            2000,
                        ).unwrap();
                        sim.dut_mut().set_rst_n(0); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                        for _ in 0..2 {
                            sim.time_inc(5); sim.dut_mut().set_clk(1); sim.eval().unwrap();
                            sim.time_inc(5); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                        }
                        sim.dut_mut().set_rst_n(1);
                        let mut snap = None;
                        let mut c = 0;
                        while sim.dut().done() == 0 && c < 200 {
                            if c == 18 { snap = Some(sim.snapshot().unwrap()); }
                            sim.time_inc(5); sim.dut_mut().set_clk(1); sim.eval().unwrap();
                            sim.time_inc(5); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                            c += 1;
                        }
                        let d1 = sim.dut().digest();
                        assert_eq!(sim.device(didx).read_mem(0).unwrap().a, 0xa50000ee);
                        sim.restore(snap.as_ref().unwrap()).unwrap();
                        let mut rc = 18;
                        while sim.dut().done() == 0 && rc < 200 {
                            sim.time_inc(5); sim.dut_mut().set_clk(1); sim.eval().unwrap();
                            sim.time_inc(5); sim.dut_mut().set_clk(0); sim.eval().unwrap();
                            rc += 1;
                        }
                        assert_eq!(sim.dut().digest(), d1);
                        assert_eq!(rc, c);
                        sim.final_session().unwrap();

                        // Rust host survives real SIGSEGV inside isolated worker
                        let cfg_crash = format!("worker={}|plugin={}|timeout_ms=1000|allow_heap=0|check_canaries=1|inner=mode=crash", worker, faulty);
                        let mut dc = GuardedCosimDevice::open_plugin("iso_crash", proxy, &cfg_crash, CosimOptions::default()).unwrap();
                        let mut out = [W4::lit(0)];
                        assert_eq!(dc.step(777, &[W4::lit(1)], &mut out).err().unwrap().status, CosimStatus::ErrCrash);

                        // Rust host survives infinite loop hang via watchdog timeout
                        let cfg_hang = format!("worker={}|plugin={}|timeout_ms=150|allow_heap=0|check_canaries=1|inner=mode=hang", worker, faulty);
                        let mut dh = GuardedCosimDevice::open_plugin("iso_hang", proxy, &cfg_hang, CosimOptions::default()).unwrap();
                        let err_h = dh.step(888, &[W4::lit(1)], &mut out).err().unwrap();
                        assert_eq!(err_h.status, CosimStatus::ErrCrash);
                        assert!(err_h.detail.contains("timed out"));
                    }
                    """);
                var (rsRun, rsOut, rsErr) = await RunAsync("cargo", ["test", "--release", "-p", "velosim_dram_controller_cosim", "--test", "isolated_worker"], rsSdk);
                Assert.That(rsRun, Is.Zero, rsErr + "\n" + rsOut);
            }
        }
        finally
        {
            try { Directory.Delete(root, recursive: true); } catch { }
        }
    }

    private static string SharedLibraryExtension => OperatingSystem.IsWindows() ? ".dll" : OperatingSystem.IsMacOS() ? ".dylib" : ".so";

    // Windows code is always position independent, and Clang there rejects -fPIC.
    private static string[] PositionIndependent => OperatingSystem.IsWindows() ? [] : ["-fPIC"];

    // The native Windows build uses the LLVM release, whose installer does not add itself to PATH.
    private static string CxxCompiler
    {
        get
        {
            if (!OperatingSystem.IsWindows()) return "g++";
            string installed = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "LLVM", "bin", "clang++.exe");
            return File.Exists(installed) ? installed : "clang++";
        }
    }

    // The generated runtime needs unsigned __int128, which cl.exe does not have.
    private static string[] CMakeCompiler => OperatingSystem.IsWindows() ? 
        ["-DCMAKE_CXX_COMPILER=" + CxxCompiler.Replace('\\', '/'), "-DCMAKE_C_COMPILER=" + CxxCompiler.Replace('\\', '/').Replace("clang++", "clang")] : [];

    private static string FindRepoRoot()
    {
        for (var d = new DirectoryInfo(Environment.CurrentDirectory); d is not null; d = d.Parent)
            if (File.Exists(Path.Combine(d.FullName, "native", "cosim", "velosim_cosim.h"))) return d.FullName;
        throw new InvalidOperationException("Could not locate VeloSim repository root.");
    }

    private static bool ToolExists(string name)
    {
        try
        {
            using var p = Process.Start(new ProcessStartInfo(name, "--version") { RedirectStandardOutput = true, RedirectStandardError = true });
            if (p is null) return false;
            p.WaitForExit(3000);
            return p.ExitCode == 0;
        }
        catch { return false; }
    }

    private static async Task<(int Code, string StdOut, string StdErr)> RunAsync(string exe, string[] args, string cwd)
    {
        var psi = new ProcessStartInfo(exe) { WorkingDirectory = cwd, RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (string a in args) psi.ArgumentList.Add(a);
        using var p = Process.Start(psi) ?? throw new InvalidOperationException("Failed to start " + exe);
        var o = p.StandardOutput.ReadToEndAsync();
        var e = p.StandardError.ReadToEndAsync();
        await p.WaitForExitAsync();
        return (p.ExitCode, await o, await e);
    }
}
