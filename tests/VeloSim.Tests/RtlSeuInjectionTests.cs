using System.Diagnostics;
using NUnit.Framework;

namespace VeloSim.Tests;

public sealed class RtlSeuInjectionTests
{
    // Sequential design with an internal state register (`state_reg`), a 16-bit memory (`ram`),
    // and combinational output (`y = state_reg ^ rdata`) so we verify internal register SEU,
    // combinational propagation, transient overwrite on next clock/reset, and memory bit-flips.
    private const string SeuDutIr = """
        {
          "format": "velosim.rtl.v1",
          "signals": [
            {"name": "clk", "width": 1, "direction": "input"},
            {"name": "rst", "width": 1, "direction": "input"},
            {"name": "we", "width": 1, "direction": "input"},
            {"name": "addr", "width": 2, "direction": "input"},
            {"name": "din", "width": 16, "direction": "input"},
            {"name": "state_reg", "width": 16, "direction": "internal"},
            {"name": "rdata", "width": 16, "direction": "output"},
            {"name": "y", "width": 16, "direction": "output"}
          ],
          "memories": [
            {"name": "ram", "width": 16, "depth": 4}
          ],
          "continuous": [
            {
              "target": {"kind": "ref", "name": "y"},
              "value": {
                "kind": "bitxor",
                "args": [
                  {"kind": "ref", "name": "state_reg"},
                  {"kind": "ref", "name": "rdata"}
                ]
              }
            }
          ],
          "clock": "clk",
          "body": {
            "kind": "process",
            "events": [{"signal": "clk", "edge": "posedge"}],
            "body": {
              "kind": "if",
              "condition": {"kind": "ref", "name": "rst"},
              "then": {
                "kind": "block",
                "items": [
                  {"kind": "nba", "target": {"kind": "ref", "name": "state_reg"}, "value": {"kind": "const", "bits": "0000000000000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "rdata"}, "value": {"kind": "const", "bits": "0000000000000000"}}
                ]
              },
              "else": {
                "kind": "block",
                "items": [
                  {"kind": "nba", "target": {"kind": "ref", "name": "state_reg"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "state_reg"}, {"kind": "ref", "name": "din"}]}},
                  {
                    "kind": "if",
                    "condition": {"kind": "ref", "name": "we"},
                    "then": {"kind": "nba", "target": {"kind": "index", "name": "ram", "index": {"kind": "ref", "name": "addr"}}, "value": {"kind": "ref", "name": "din"}},
                    "else": {"kind": "block", "items": []}
                  },
                  {"kind": "nba", "target": {"kind": "ref", "name": "rdata"}, "value": {"kind": "index", "name": "ram", "index": {"kind": "ref", "name": "addr"}}}
                ]
              }
            }
          }
        }
        """;

    [TestCase(RtlStateMode.FourState)]
    [TestCase(RtlStateMode.TwoState)]
    public async Task ScalarCppSeuInjectionWorksEndToEnd(RtlStateMode mode)
    {
        string dir = CreateTempDir($"seu-cpp-scalar-{mode}");
        try
        {
            await RtlExternalSdk.ExportAsync(WriteIr(dir), "seu_dut", dir, stateMode: mode, target: RtlTargetLanguage.Cpp);
            string driver = """
                #include "Vseu_dut.h"
                #include <iostream>
                #include <stdexcept>
                int main() {
                    Vseu_dut dut;
                    auto findSig = [&](const std::string& n) -> size_t {
                        for (size_t i = 0; i < dut.signals().size(); ++i)
                            if (dut.signals()[i].name == n) return i;
                        throw std::runtime_error("missing signal " + n);
                    };
                    size_t regId = findSig("state_reg");
                    size_t yId = findSig("y");
                    auto tick = [&](uint64_t rst, uint64_t we, uint64_t addr, uint64_t din) {
                        dut.rst = rst; dut.we = we; dut.addr = addr; dut.din = din;
                        dut.clk = 0; dut.eval();
                        dut.clk = 1; dut.eval();
                    };

                    // 4-state: before reset, state_reg is X; flipping bit 0 must preserve X.
                    if (dut.get(regId).x.limb[0] != 0) {
                        dut.flipSignalBit(regId, 0);
                        if ((dut.get(regId).x.limb[0] & 1ULL) == 0) return 10;
                    }

                    // Reset and write ram[1] = 0x1000, state_reg = 0x0010
                    tick(1, 0, 0, 0);
                    tick(0, 1, 1, 0x0010);
                    tick(0, 0, 1, 0x0000);
                    // state_reg == 0x0010, rdata == 0x0010, y == 0
                    if (dut.get(regId).v.limb[0] != 0x0010 || dut.get(yId).v.limb[0] != 0) return 11;

                    // 1. Transient SEU bit-flip on internal register state_reg bit 3 (0x0010 -> 0x0018)
                    dut.flipSignalBit(regId, 3);
                    dut.eval();
                    if (dut.get(regId).v.limb[0] != 0x0018) return 12;
                    if (dut.get(yId).v.limb[0] != 0x0008) return 13;

                    // 2. Transient: next clock adds din=1 -> state_reg becomes 0x0019 (not stuck!)
                    tick(0, 0, 1, 1);
                    if (dut.get(regId).v.limb[0] != 0x0019) return 14;

                    // 3. Transient depositSignal on internal register
                    dut.depositSignal(regId, vsrtl::word(0x0040, 0, 0, 16));
                    dut.eval();
                    if (dut.get(regId).v.limb[0] != 0x0040) return 15;
                    tick(0, 0, 1, 2);
                    if (dut.get(regId).v.limb[0] != 0x0042) return 16;

                    // 4. Memory SEU flipMemoryBit on ram[1] bit 2 (0x0010 -> 0x0014)
                    dut.flipMemoryBit(0, 1, 2);
                    tick(0, 0, 1, 0);
                    if (static_cast<uint64_t>(dut.rdata) != 0x0014) return 17;

                    // 5. Force takes precedence over SEU flip/deposit
                    dut.forceSignal(regId, vsrtl::word(0x00AA, 0, 0, 16));
                    dut.flipSignalBit(regId, 0);
                    dut.depositSignal(regId, vsrtl::word(0x0055, 0, 0, 16));
                    if (dut.get(regId).v.limb[0] != 0x00AA) return 18;
                    dut.releaseSignal(regId);

                    // 6. Fail-closed bounds checks
                    bool threw = false;
                    try { dut.flipSignalBit(regId, 16); } catch (const std::out_of_range&) { threw = true; }
                    if (!threw) return 19;
                    threw = false;
                    try { dut.flipMemoryBit(0, 1, 16); } catch (const std::out_of_range&) { threw = true; }
                    if (!threw) return 20;

                    std::cout << "OK\n";
                    return 0;
                }
                """;
            File.WriteAllText(Path.Combine(dir, "driver.cpp"), driver);
            string exe = Path.Combine(dir, "driver");
            RunCommand("g++", $"-std=c++20 -O2 -I\"{dir}\" \"{Path.Combine(dir, "driver.cpp")}\" \"{Path.Combine(dir, "vpi.cpp")}\" -o \"{exe}\"", dir);
            string stdout = RunCommand(exe, "", dir);
            Assert.That(stdout.Trim(), Is.EqualTo("OK"));
        }
        finally { TryDelete(dir); }
    }

    [TestCase(RtlStateMode.FourState)]
    [TestCase(RtlStateMode.TwoState)]
    public async Task ScalarRustSeuInjectionWorksEndToEnd(RtlStateMode mode)
    {
        string dir = CreateTempDir($"seu-rust-scalar-{mode}");
        try
        {
            await RtlExternalSdk.ExportAsync(WriteIr(dir), "seu_dut", dir, stateMode: mode, target: RtlTargetLanguage.Rust);
            string testBin = """
                use velosim_seu_dut::{Vseu_dut, runtime::W64};
                fn main() {
                    let mut dut = Vseu_dut::new();
                    let reg_id = dut.signal_by_name("state_reg").expect("state_reg");
                    let y_id = dut.signal_by_name("y").expect("y");
                    let tick = |d: &mut Vseu_dut, rst: u64, we: u64, addr: u64, din: u64| {
                        d.set_rst(rst); d.set_we(we); d.set_addr(addr); d.set_din(din);
                        d.set_clk(0); d.eval();
                        d.set_clk(1); d.eval();
                    };

                    if dut.get_signal(reg_id).unwrap().x != 0 {
                        dut.flip_signal_bit(reg_id, 0).unwrap();
                        assert_ne!(dut.get_signal(reg_id).unwrap().x & 1, 0);
                    }

                    tick(&mut dut, 1, 0, 0, 0);
                    tick(&mut dut, 0, 1, 1, 0x0010);
                    tick(&mut dut, 0, 0, 1, 0x0000);
                    assert_eq!(dut.get_signal(reg_id).unwrap().v, 0x0010);
                    assert_eq!(dut.get_signal(y_id).unwrap().v, 0);

                    dut.flip_signal_bit(reg_id, 3).unwrap();
                    dut.eval();
                    assert_eq!(dut.get_signal(reg_id).unwrap().v, 0x0018);
                    assert_eq!(dut.get_signal(y_id).unwrap().v, 0x0008);

                    tick(&mut dut, 0, 0, 1, 1);
                    assert_eq!(dut.get_signal(reg_id).unwrap().v, 0x0019);

                    dut.deposit_signal(reg_id, W64::lit(0x0040, 16)).unwrap();
                    dut.eval();
                    assert_eq!(dut.get_signal(reg_id).unwrap().v, 0x0040);
                    tick(&mut dut, 0, 0, 1, 2);
                    assert_eq!(dut.get_signal(reg_id).unwrap().v, 0x0042);

                    dut.flip_memory_bit(0, 1, 2).unwrap();
                    tick(&mut dut, 0, 0, 1, 0);
                    assert_eq!(dut.rdata(), 0x0014);

                    dut.force_signal(reg_id, W64::lit(0x00AA, 16));
                    dut.flip_signal_bit(reg_id, 0).unwrap();
                    dut.deposit_signal(reg_id, W64::lit(0x0055, 16)).unwrap();
                    assert_eq!(dut.get_signal(reg_id).unwrap().v, 0x00AA);
                    dut.release_signal(reg_id);

                    assert!(dut.flip_signal_bit(reg_id, 16).is_err());
                    assert!(dut.flip_memory_bit(0, 1, 16).is_err());
                    println!("OK");
                }
                """;
            Directory.CreateDirectory(Path.Combine(dir, "src", "bin"));
            File.WriteAllText(Path.Combine(dir, "src", "bin", "seu_driver.rs"), testBin);
            string stdout = RunCommand("cargo", "run --quiet --bin seu_driver", dir);
            Assert.That(stdout.Trim(), Is.EqualTo("OK"));
        }
        finally { TryDelete(dir); }
    }

    [TestCase(RtlStateMode.FourState)]
    [TestCase(RtlStateMode.TwoState)]
    public async Task ScalarCSharpSeuInjectionWorksEndToEnd(RtlStateMode mode)
    {
        string dir = CreateTempDir($"seu-cs-scalar-{mode}");
        try
        {
            await RtlExternalSdk.ExportAsync(WriteIr(dir), "seu_dut", dir, stateMode: mode, target: RtlTargetLanguage.CSharp);
            string appDir = dir + "-app";
            Directory.CreateDirectory(appDir);
            File.WriteAllText(Path.Combine(appDir, "app.csproj"), $$"""
                <Project Sdk="Microsoft.NET.Sdk">
                  <PropertyGroup>
                    <OutputType>Exe</OutputType>
                    <TargetFramework>net11.0</TargetFramework>
                    <LangVersion>15.0</LangVersion>
                    <Nullable>enable</Nullable>
                    <ImplicitUsings>enable</ImplicitUsings>
                    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
                  </PropertyGroup>
                  <ItemGroup>
                    <ProjectReference Include="{{Path.Combine(dir, "Vseu_dut.csproj")}}" />
                  </ItemGroup>
                </Project>
                """);
            File.WriteAllText(Path.Combine(appDir, "Program.cs"), """
                using VeloSim.Generated;
                var dut = new Vseu_dut();
                int regId = dut.SignalByName("state_reg");
                int yId = dut.SignalByName("y");
                void Tick(ulong rst, ulong we, ulong addr, ulong din) {
                    dut.rst = rst; dut.we = we; dut.addr = addr; dut.din = din;
                    dut.clk = 0; dut.Eval();
                    dut.clk = 1; dut.Eval();
                }

                if (dut.GetSignal(regId).X != 0UL) {
                    dut.FlipSignalBit(regId, 0);
                    if ((dut.GetSignal(regId).X & 1UL) == 0UL) throw new Exception("X not preserved");
                }

                Tick(1, 0, 0, 0);
                Tick(0, 1, 1, 0x0010);
                Tick(0, 0, 1, 0x0000);
                if (dut.GetSignal(regId).V != 0x0010UL || dut.GetSignal(yId).V != 0UL) throw new Exception("init mismatch");

                dut.FlipSignalBit(regId, 3);
                dut.Eval();
                if (dut.GetSignal(regId).V != 0x0018UL || dut.GetSignal(yId).V != 0x0008UL) throw new Exception("flip mismatch");

                Tick(0, 0, 1, 1);
                if (dut.GetSignal(regId).V != 0x0019UL) throw new Exception("transient mismatch");

                dut.DepositSignal(regId, new W64(0x0040UL, 0UL, 0UL, 16));
                dut.Eval();
                if (dut.GetSignal(regId).V != 0x0040UL) throw new Exception("deposit mismatch");
                Tick(0, 0, 1, 2);
                if (dut.GetSignal(regId).V != 0x0042UL) throw new Exception("post-deposit mismatch");

                dut.FlipMemoryBit(0, 1, 2);
                Tick(0, 0, 1, 0);
                if (dut.rdata != 0x0014UL) throw new Exception("mem flip mismatch");

                dut.ForceSignal(regId, new W64(0x00AAUL, 0UL, 0UL, 16));
                dut.FlipSignalBit(regId, 0);
                dut.DepositSignal(regId, new W64(0x0055UL, 0UL, 0UL, 16));
                if (dut.GetSignal(regId).V != 0x00AAUL) throw new Exception("force precedence failed");
                dut.ReleaseSignal(regId);

                bool threw = false;
                try { dut.FlipSignalBit(regId, 16); } catch (ArgumentOutOfRangeException) { threw = true; }
                if (!threw) throw new Exception("expected bit range check");
                threw = false;
                try { dut.FlipMemoryBit(0, 1, 16); } catch (ArgumentOutOfRangeException) { threw = true; }
                if (!threw) throw new Exception("expected mem bit range check");

                Console.WriteLine("OK");
                """);
            string stdout = RunCommand("dotnet", "run --nologo", appDir);
            Assert.That(stdout.Trim(), Is.EqualTo("OK"));
        }
        finally { TryDelete(dir); }
    }

    [TestCase(4, RtlStateMode.FourState)]
    [TestCase(8, RtlStateMode.TwoState)]
    public async Task SimdCSharpInternalSeuCampaignWorksEndToEnd(int lanes, RtlStateMode mode)
    {
        string dir = CreateTempDir($"seu-cs-simd-{lanes}-{mode}");
        try
        {
            await RtlExternalSdk.ExportAsync(WriteIr(dir), "seu_dut", dir, stateMode: mode, target: RtlTargetLanguage.CSharp, lanes: lanes);
            string appDir = dir + "-app";
            Directory.CreateDirectory(appDir);
            File.WriteAllText(Path.Combine(appDir, "app.csproj"), $$"""
                <Project Sdk="Microsoft.NET.Sdk">
                  <PropertyGroup>
                    <OutputType>Exe</OutputType>
                    <TargetFramework>net11.0</TargetFramework>
                    <LangVersion>15.0</LangVersion>
                    <Nullable>enable</Nullable>
                    <ImplicitUsings>enable</ImplicitUsings>
                    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
                  </PropertyGroup>
                  <ItemGroup>
                    <ProjectReference Include="{{Path.Combine(dir, "Vseu_dut.csproj")}}" />
                  </ItemGroup>
                </Project>
                """);
            File.WriteAllText(Path.Combine(appDir, "Program.cs"), """
                using VeloSim.Generated;
                var dut = new Vseu_dut();
                int regId = dut.SignalByName("state_reg");
                if (regId < 0 || dut.SignalWidth(regId) != 16) throw new Exception("meta");
                void TickAll(ulong rst, ulong we, ulong addr, ulong din) {
                    dut.Set_rst_All(rst); dut.Set_we_All(we); dut.Set_addr_All(addr); dut.Set_din_All(din);
                    dut.Set_clk_All(0); dut.Eval();
                    dut.Set_clk_All(1); dut.Eval();
                }

                TickAll(1, 0, 0, 0);
                TickAll(0, 1, 1, 0x0010);
                TickAll(0, 0, 1, 0x0000);
                if (dut.AnyStateDivergedMask(0) != 0U) throw new Exception("expected zero initial divergence");

                // Inject SEUs on lanes 1, 2 (register bit-flips) and lane 3 (memory bit-flip) while lane 0 stays golden!
                dut.FlipSignalBit(1, regId, 0);
                dut.FlipSignalBit(2, regId, 4);
                dut.FlipMemoryBit(3, 0, 1, 2);
                dut.Eval();

                // Internal register diverged on lanes 1 and 2 (0b0110 = 6)
                if (dut.DivergedMaskSignal(regId, 0) != 0b0110U) throw new Exception($"reg div={dut.DivergedMaskSignal(regId, 0)}");
                if (dut.DivergedMask_y(0) != 0b0110U) throw new Exception($"y div={dut.DivergedMask_y(0)}");
                if (dut.AnyStateDivergedMask(0) != 0b0110U) throw new Exception($"any div={dut.AnyStateDivergedMask(0)}");

                // Next cycle reads ram[1], exposing lane 3's memory SEU on rdata & y -> lanes 1,2,3 all diverge (0b1110 = 14)
                TickAll(0, 0, 1, 1);
                if (dut.DivergedMask_rdata(0) != 0b1000U) throw new Exception($"rdata div={dut.DivergedMask_rdata(0)}");
                if (dut.DivergedMask_y(0) != 0b1110U) throw new Exception($"y div2={dut.DivergedMask_y(0)}");

                // Reset clears transient register SEUs -> state_reg & y return to 0 divergence across all lanes!
                TickAll(1, 0, 0, 0);
                if (dut.AnyStateDivergedMask(0) != 0U) throw new Exception("reset should clear transient SEUs");

                Console.WriteLine("OK");
                """);
            string stdout = RunCommand("dotnet", "run --nologo", appDir);
            Assert.That(stdout.Trim(), Is.EqualTo("OK"));
        }
        finally { TryDelete(dir); }
    }

    [TestCase(4, RtlStateMode.FourState)]
    [TestCase(8, RtlStateMode.TwoState)]
    public async Task SimdRustInternalSeuCampaignWorksEndToEnd(int lanes, RtlStateMode mode)
    {
        string dir = CreateTempDir($"seu-rs-simd-{lanes}-{mode}");
        try
        {
            await RtlExternalSdk.ExportAsync(WriteIr(dir), "seu_dut", dir, stateMode: mode, target: RtlTargetLanguage.Rust, lanes: lanes);
            string setSuffix = mode == RtlStateMode.TwoState ? "all" : "all_u64";
            string bin = $$"""
                use velosim_seu_dut::Vseu_dut;
                fn main() {
                    let mut dut = Vseu_dut::new();
                    let reg_id = dut.signal_by_name("state_reg").expect("state_reg");
                    assert_eq!(dut.signal_width(reg_id), Some(16));
                    let tick_all = |d: &mut Vseu_dut, rst: u64, we: u64, addr: u64, din: u64| {
                        d.set_rst_{{setSuffix}}(rst);
                        d.set_we_{{setSuffix}}(we);
                        d.set_addr_{{setSuffix}}(addr);
                        d.set_din_{{setSuffix}}(din);
                        d.set_clk_{{setSuffix}}(0); d.eval();
                        d.set_clk_{{setSuffix}}(1); d.eval();
                    };

                    tick_all(&mut dut, 1, 0, 0, 0);
                    tick_all(&mut dut, 0, 1, 1, 0x0010);
                    tick_all(&mut dut, 0, 0, 1, 0x0000);
                    assert_eq!(dut.any_state_diverged_mask(0), 0);

                    dut.flip_signal_bit(1, reg_id, 0).unwrap();
                    dut.flip_signal_bit(2, reg_id, 4).unwrap();
                    dut.flip_memory_bit(3, 0, 1, 2).unwrap();
                    dut.eval();

                    assert_eq!(dut.diverged_mask_signal(reg_id, 0).unwrap(), 0b0110);
                    assert_eq!(dut.diverged_mask_y(0), 0b0110);
                    assert_eq!(dut.any_state_diverged_mask(0), 0b0110);

                    tick_all(&mut dut, 0, 0, 1, 1);
                    assert_eq!(dut.diverged_mask_rdata(0), 0b1000);
                    assert_eq!(dut.diverged_mask_y(0), 0b1110);

                    tick_all(&mut dut, 1, 0, 0, 0);
                    assert_eq!(dut.any_state_diverged_mask(0), 0);
                    assert!(dut.flip_signal_bit(0, reg_id, 16).is_err());
                    println!("OK");
                }
                """;
            Directory.CreateDirectory(Path.Combine(dir, "src", "bin"));
            File.WriteAllText(Path.Combine(dir, "src", "bin", "seu_simd.rs"), bin);
            string stdout = RunCommand("cargo", "run --quiet --bin seu_simd", dir);
            Assert.That(stdout.Trim(), Is.EqualTo("OK"));
        }
        finally { TryDelete(dir); }
    }

    [TestCase(4, RtlStateMode.FourState)]
    [TestCase(8, RtlStateMode.TwoState)]
    public async Task SimdCppInternalSeuCampaignWorksEndToEnd(int lanes, RtlStateMode mode)
    {
        string dir = CreateTempDir($"seu-cpp-simd-{lanes}-{mode}");
        try
        {
            await RtlExternalSdk.ExportAsync(WriteIr(dir), "seu_dut", dir, stateMode: mode, target: RtlTargetLanguage.Cpp, lanes: lanes);
            string setSuffix = mode == RtlStateMode.TwoState ? "all" : "all_u64";
            string driver = $$"""
                #include "Vseu_dut.h"
                #include <iostream>
                #include <stdexcept>
                int main() {
                    Vseu_dut dut;
                    int regId = dut.signalByName("state_reg");
                    if (regId < 0 || dut.signalWidth(regId) != 16) return 10;
                    auto tickAll = [&](uint64_t rst, uint64_t we, uint64_t addr, uint64_t din) {
                        dut.set_rst_{{setSuffix}}(rst);
                        dut.set_we_{{setSuffix}}(we);
                        dut.set_addr_{{setSuffix}}(addr);
                        dut.set_din_{{setSuffix}}(din);
                        dut.set_clk_{{setSuffix}}(0); dut.eval();
                        dut.set_clk_{{setSuffix}}(1); dut.eval();
                    };

                    tickAll(1, 0, 0, 0);
                    tickAll(0, 1, 1, 0x0010);
                    tickAll(0, 0, 1, 0x0000);
                    if (dut.anyStateDivergedMask(0) != 0U) return 11;

                    dut.flipSignalBit(1, regId, 0);
                    dut.flipSignalBit(2, regId, 4);
                    dut.flipMemoryBit(3, 0, 1, 2);
                    dut.eval();

                    if (dut.divergedMaskSignal(regId, 0) != 0b0110U) return 12;
                    if (dut.diverged_mask_y(0) != 0b0110U) return 13;
                    if (dut.anyStateDivergedMask(0) != 0b0110U) return 14;

                    tickAll(0, 0, 1, 1);
                    if (dut.diverged_mask_rdata(0) != 0b1000U) return 15;
                    if (dut.diverged_mask_y(0) != 0b1110U) return 16;

                    tickAll(1, 0, 0, 0);
                    if (dut.anyStateDivergedMask(0) != 0U) return 17;

                    bool threw = false;
                    try { dut.flipSignalBit(0, regId, 16); } catch (const std::out_of_range&) { threw = true; }
                    if (!threw) return 18;

                    std::cout << "OK\n";
                    return 0;
                }
                """;
            File.WriteAllText(Path.Combine(dir, "driver.cpp"), driver);
            string exe = Path.Combine(dir, "driver");
            RunCommand("g++", $"-std=c++20 -O2 -I\"{dir}\" \"{Path.Combine(dir, "driver.cpp")}\" -o \"{exe}\"", dir);
            string stdout = RunCommand(exe, "", dir);
            Assert.That(stdout.Trim(), Is.EqualTo("OK"));
        }
        finally { TryDelete(dir); }
    }

    private static string WriteIr(string dir)
    {
        string path = dir + ".rtl.json";
        File.WriteAllText(path, SeuDutIr);
        return path;
    }

    private static string CreateTempDir(string prefix)
    {
        string path = Path.Combine(Path.GetTempPath(), $"velosim-{prefix}-{Guid.NewGuid():N}");
        Directory.CreateDirectory(path);
        return path;
    }

    private static void TryDelete(string path)
    {
        try { if (Directory.Exists(path)) Directory.Delete(path, recursive: true); } catch { }
        try { if (Directory.Exists(path + "-app")) Directory.Delete(path + "-app", recursive: true); } catch { }
        try { if (File.Exists(path + ".rtl.json")) File.Delete(path + ".rtl.json"); } catch { }
    }

    private static string RunCommand(string fileName, string args, string cwd)
    {
        using var proc = new Process
        {
            StartInfo = new ProcessStartInfo
            {
                FileName = fileName,
                Arguments = args,
                WorkingDirectory = cwd,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false
            }
        };
        proc.Start();
        string stdout = proc.StandardOutput.ReadToEnd();
        string stderr = proc.StandardError.ReadToEnd();
        proc.WaitForExit();
        Assert.That(proc.ExitCode, Is.EqualTo(0), $"{fileName} {args} failed:\nSTDOUT:\n{stdout}\nSTDERR:\n{stderr}");
        return stdout;
    }
}
