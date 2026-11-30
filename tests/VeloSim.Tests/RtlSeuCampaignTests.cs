using System.Text.Json;
using NUnit.Framework;

namespace VeloSim.Tests;

public sealed class RtlSeuCampaignTests
{
    // Hierarchical Hi-Rel DUT with:
    // - u_dcls.lane_a_reg & u_dcls.lane_b_reg: Dual-Core Lockstep (DCLS) redundant accumulators; mismatch asserts lockstep_err!
    // - u_unprot.data_reg: Unprotected register driving functional output dout (SEU -> SDC!)
    // - u_unprot.shadow_reg: Internal register not driving any output (SEU -> Latent!)
    // - u_comb.mix_wire: Combinational wire captured into u_unprot.data_reg (SET -> SDC!)
    private const string HiRelDclsIr = """
        {
          "format": "velosim.rtl.v1",
          "signals": [
            {"name": "clk", "width": 1, "direction": "input"},
            {"name": "rst", "width": 1, "direction": "input"},
            {"name": "din", "width": 8, "direction": "input"},
            {"name": "dcls_a", "path": "u_dcls.lane_a_reg", "width": 8, "direction": "internal"},
            {"name": "dcls_b", "path": "u_dcls.lane_b_reg", "width": 8, "direction": "internal"},
            {"name": "unprot_data", "path": "u_unprot.data_reg", "width": 8, "direction": "internal"},
            {"name": "unprot_shadow", "path": "u_unprot.shadow_reg", "width": 8, "direction": "internal"},
            {"name": "comb_mix", "path": "u_comb.mix_wire", "width": 8, "direction": "internal"},
            {"name": "dout", "width": 8, "direction": "output"},
            {"name": "lockstep_err", "width": 1, "direction": "output"}
          ],
          "memories": [],
          "continuous": [
            {
              "target": {"kind": "ref", "name": "comb_mix"},
              "value": {"kind": "add", "args": [{"kind": "ref", "name": "din"}, {"kind": "const", "bits": "00000001"}]}
            },
            {
              "target": {"kind": "ref", "name": "lockstep_err"},
              "value": {"kind": "neq", "args": [{"kind": "ref", "name": "dcls_a"}, {"kind": "ref", "name": "dcls_b"}]}
            },
            {
              "target": {"kind": "ref", "name": "dout"},
              "value": {"kind": "bitxor", "args": [{"kind": "ref", "name": "dcls_a"}, {"kind": "ref", "name": "unprot_data"}]}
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
                  {"kind": "nba", "target": {"kind": "ref", "name": "dcls_a"}, "value": {"kind": "const", "bits": "00000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dcls_b"}, "value": {"kind": "const", "bits": "00000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "unprot_data"}, "value": {"kind": "const", "bits": "00000000"}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "unprot_shadow"}, "value": {"kind": "const", "bits": "00000000"}}
                ]
              },
              "else": {
                "kind": "block",
                "items": [
                  {"kind": "nba", "target": {"kind": "ref", "name": "dcls_a"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "dcls_a"}, {"kind": "ref", "name": "din"}]}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "dcls_b"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "dcls_b"}, {"kind": "ref", "name": "din"}]}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "unprot_data"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "unprot_data"}, {"kind": "ref", "name": "comb_mix"}]}},
                  {"kind": "nba", "target": {"kind": "ref", "name": "unprot_shadow"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "unprot_shadow"}, {"kind": "ref", "name": "din"}]}}
                ]
              }
            }
          }
        }
        """;

    private static List<RtlStimulusCycle> BuildStimulus()
    {
        var list = new List<RtlStimulusCycle>();
        void Tick(ulong rst, ulong din)
        {
            list.Add(new RtlStimulusCycle(new Dictionary<string, ulong> { ["clk"] = 0, ["rst"] = rst, ["din"] = din }));
            list.Add(new RtlStimulusCycle(new Dictionary<string, ulong> { ["clk"] = 1, ["rst"] = rst, ["din"] = din }));
        }
        Tick(1, 0); // cycles 0, 1: reset
        Tick(0, 3); // cycles 2, 3
        Tick(0, 5); // cycles 4, 5
        Tick(0, 7); // cycles 6, 7
        Tick(0, 9); // cycles 8, 9
        return list;
    }

    [Test]
    public void PlanCampaignScopesByModuleAndFaultModel()
    {
        var dclsFaults = RtlSeuCampaignEngine.PlanCampaign(HiRelDclsIr, 10, new RtlSeuCampaignConfig
        {
            IncludeModules = ["u_dcls"],
            Samples = 20,
            Seed = 42
        });
        Assert.That(dclsFaults.Count, Is.EqualTo(20));
        Assert.That(dclsFaults.All(f => f.TargetName.StartsWith("u_dcls.", StringComparison.Ordinal)), Is.True);

        var setFaults = RtlSeuCampaignEngine.PlanCampaign(HiRelDclsIr, 10, new RtlSeuCampaignConfig
        {
            FaultModel = RtlFaultModel.Set,
            IncludeModules = ["u_comb"],
            Samples = 10,
            Seed = 42
        });
        Assert.That(setFaults.Count, Is.EqualTo(10));
        Assert.That(setFaults.All(f => f.TargetName == "u_comb.mix_wire"), Is.True);
    }

    [TestCase(RtlTargetLanguage.Cpp, 8)]
    [TestCase(RtlTargetLanguage.Cpp, 1)]
    [TestCase(RtlTargetLanguage.Rust, 4)]
    [TestCase(RtlTargetLanguage.CSharp, 8)]
    public async Task DclsModuleAchieves100PercentDiagnosticCoverageAcrossTargets(RtlTargetLanguage target, int lanes)
    {
        var stimulus = BuildStimulus();
        var report = await RtlSeuCampaignEngine.RunCampaignAsync(HiRelDclsIr, "hirel_dcls", stimulus, new RtlSeuCampaignConfig
        {
            FaultModel = RtlFaultModel.Seu,
            IncludeModules = ["u_dcls"],
            SafetySignals = ["lockstep_err"],
            Samples = 14,
            Seed = 1337,
            MinInjectCycle = 2,
            MaxInjectCycle = 6,
            SimdLanes = lanes,
            Target = target,
            MinDiagnosticCoverage = 100.0,
            MaxSdcRate = 0.0
        });

        Assert.That(report.TotalFaults, Is.EqualTo(14));
        Assert.That(report.DetectedCount, Is.EqualTo(14), report.FormatConsoleSummary());
        Assert.That(report.SdcCount, Is.EqualTo(0));
        Assert.That(report.DiagnosticCoveragePercent, Is.EqualTo(100.0));
        Assert.That(report.PassedThresholds, Is.True);
        Assert.That(report.PerModule.Single().Module, Is.EqualTo("u_dcls"));
    }

    [Test]
    public async Task DirectedFaultsClassifyDetectedSdcLatentMaskedAndMbuSetStuckAt()
    {
        var stimulus = BuildStimulus();
        // Add a trailing reset tick on cycles 10, 11 for a masked-by-reset check if needed,
        // or test directly with directed faults:
        // Signal IDs in HiRelDclsIr: dcls_a=3, dcls_b=4, unprot_data=5, unprot_shadow=6, comb_mix=7
        var directed = new RtlFaultInjection[]
        {
            // 1. SEU on u_dcls.lane_a_reg at cycle 3 -> Detected by lockstep_err
            new(1, RtlFaultModel.Seu, "u_dcls.lane_a_reg", 3, false, 0, 2, 1, 3, "u_dcls"),
            // 2. MBU (2-bit) on u_dcls.lane_b_reg at cycle 3 -> Detected by lockstep_err
            new(2, RtlFaultModel.Mbu, "u_dcls.lane_b_reg", 4, false, 0, 1, 2, 3, "u_dcls"),
            // 3. SEU on u_unprot.data_reg at cycle 3 -> SDC (corrupts dout without lockstep_err)
            new(3, RtlFaultModel.Seu, "u_unprot.data_reg", 5, false, 0, 0, 1, 3, "u_unprot"),
            // 4. SEU on u_unprot.shadow_reg at cycle 3 -> Latent (internal state diverged, dout/err unchanged)
            new(4, RtlFaultModel.Seu, "u_unprot.shadow_reg", 6, false, 0, 3, 1, 3, "u_unprot"),
            // 5. SET glitch on u_comb.mix_wire at posedge cycle 3 -> latched into unprot_data -> SDC!
            new(5, RtlFaultModel.Set, "u_comb.mix_wire", 7, false, 0, 1, 1, 3, "u_comb"),
            // 6. Permanent StuckAt1 on u_unprot.data_reg bit 7 from cycle 3 onward -> SDC!
            new(6, RtlFaultModel.StuckAt1, "u_unprot.data_reg", 5, false, 0, 7, 1, 3, "u_unprot"),
            // 7. SEU on u_unprot.shadow_reg at cycle 0 (before reset posedge at cycle 1) -> overwritten by reset -> Masked!
            new(7, RtlFaultModel.Seu, "u_unprot.shadow_reg", 6, false, 0, 0, 1, 0, "u_unprot"),
        };

        var report = await RtlSeuCampaignEngine.RunCampaignAsync(HiRelDclsIr, "hirel_dcls", stimulus, new RtlSeuCampaignConfig
        {
            SafetySignals = ["lockstep_err"],
            SimdLanes = 8,
            Target = RtlTargetLanguage.Cpp,
            StateMode = RtlStateMode.TwoState
        }, directed);

        var byId = report.Results.ToDictionary(r => r.Fault.Id);
        Assert.That(byId[1].Classification, Is.EqualTo(RtlSeuClassification.Detected));
        Assert.That(byId[2].Classification, Is.EqualTo(RtlSeuClassification.Detected));
        Assert.That(byId[3].Classification, Is.EqualTo(RtlSeuClassification.Sdc));
        Assert.That(byId[4].Classification, Is.EqualTo(RtlSeuClassification.Latent));
        Assert.That(byId[5].Classification, Is.EqualTo(RtlSeuClassification.Sdc));
        Assert.That(byId[6].Classification, Is.EqualTo(RtlSeuClassification.Sdc));
        Assert.That(byId[7].Classification, Is.EqualTo(RtlSeuClassification.Masked));

        // Verify FMEDA JSON schema
        using var doc = JsonDocument.Parse(report.ToFmedaJson());
        Assert.That(doc.RootElement.GetProperty("format").GetString(), Is.EqualTo("velosim.fmeda.seu.v1"));
        Assert.That(doc.RootElement.GetProperty("summary").GetProperty("detected").GetInt32(), Is.EqualTo(2));
        Assert.That(doc.RootElement.GetProperty("summary").GetProperty("sdc").GetInt32(), Is.EqualTo(3));
        Assert.That(doc.RootElement.GetProperty("summary").GetProperty("latent").GetInt32(), Is.EqualTo(1));
        Assert.That(doc.RootElement.GetProperty("summary").GetProperty("masked").GetInt32(), Is.EqualTo(1));
    }

    [Test]
    public async Task CliRtlSeuEnforcesSafetyGateAndWritesFmedaReport()
    {
        string dir = Path.Combine(Path.GetTempPath(), $"velosim-cli-seu-{Guid.NewGuid():N}");
        Directory.CreateDirectory(dir);
        try
        {
            string irPath = Path.Combine(dir, "hirel_dcls.rtl.json");
            string stimPath = Path.Combine(dir, "stim.json");
            string reportPath = Path.Combine(dir, "fmeda.json");
            await File.WriteAllTextAsync(irPath, HiRelDclsIr);
            await File.WriteAllTextAsync(stimPath, JsonSerializer.Serialize(BuildStimulus().Select(c => c.Inputs)));

            // Targeting protected u_dcls module passes DC >= 95% and SDC <= 0%
            var passOut = new StringWriter();
            var passErr = new StringWriter();
            int passCode = await ToolCli.RunAsync(
                ["rtl-seu", irPath, "--top", "hirel_dcls", "--stimulus", stimPath, "--module", "u_dcls", "--safety-signals", "lockstep_err", "--samples", "7", "--min-cycle", "2", "--max-cycle", "6", "--min-dc", "95", "--max-sdc", "0", "--output-report", reportPath],
                passOut, passErr);
            Assert.That(passCode, Is.EqualTo(0), passErr.ToString());
            Assert.That(File.Exists(reportPath), Is.True);
            Assert.That(passOut.ToString(), Does.Contain("Safety Gate: PASS"));

            // Targeting unprotected u_unprot module fails DC >= 95% gate (exit code 1)
            var failOut = new StringWriter();
            var failErr = new StringWriter();
            int failCode = await ToolCli.RunAsync(
                ["rtl-seu", irPath, "--top", "hirel_dcls", "--stimulus", stimPath, "--module", "u_unprot", "--safety-signals", "lockstep_err", "--samples", "14", "--min-cycle", "2", "--max-cycle", "6", "--min-dc", "95", "--max-sdc", "0"],
                failOut, failErr);
            Assert.That(failCode, Is.EqualTo(1), failErr.ToString());
            Assert.That(failOut.ToString(), Does.Contain("Safety Gate: FAIL"));
        }
        finally
        {
            try { if (Directory.Exists(dir)) Directory.Delete(dir, recursive: true); } catch { }
        }
    }
}
