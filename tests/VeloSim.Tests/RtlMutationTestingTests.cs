using System.Text.Json;
using NUnit.Framework;

namespace VeloSim.Tests;

public sealed class RtlMutationTestingTests
{
    // Small ALU + conditional accumulator with arithmetic, comparison, bitwise, boolean condition, constant, and NBA statements.
    private const string AluDutIr = """
        {
          "format": "velosim.rtl.v1",
          "signals": [
            {"name": "clk", "width": 1, "direction": "input"},
            {"name": "rst", "width": 1, "direction": "input"},
            {"name": "mode", "width": 1, "direction": "input"},
            {"name": "a", "width": 16, "direction": "input"},
            {"name": "b", "width": 16, "direction": "input"},
            {"name": "acc", "width": 16, "direction": "output"},
            {"name": "cmp_gt", "width": 1, "direction": "output"}
          ],
          "memories": [],
          "continuous": [
            {
              "target": {"kind": "ref", "name": "cmp_gt"},
              "value": {"kind": "gt", "args": [{"kind": "ref", "name": "a"}, {"kind": "ref", "name": "b"}]}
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
                  {"kind": "nba", "target": {"kind": "ref", "name": "acc"}, "value": {"kind": "const", "bits": "0000000000000000"}}
                ]
              },
              "else": {
                "kind": "if",
                "condition": {"kind": "ref", "name": "mode"},
                "then": {
                  "kind": "block",
                  "items": [
                    {"kind": "nba", "target": {"kind": "ref", "name": "acc"}, "value": {"kind": "add", "args": [{"kind": "ref", "name": "a"}, {"kind": "ref", "name": "b"}]}}
                  ]
                },
                "else": {
                  "kind": "block",
                  "items": [
                    {"kind": "nba", "target": {"kind": "ref", "name": "acc"}, "value": {"kind": "bitxor", "args": [{"kind": "ref", "name": "a"}, {"kind": "ref", "name": "b"}]}}
                  ]
                }
              }
            }
          }
        }
        """;

    private static List<RtlStimulusCycle> BuildStimulus(bool exerciseAllModes)
    {
        var list = new List<RtlStimulusCycle>();
        void Tick(ulong rst, ulong mode, ulong a, ulong b)
        {
            list.Add(new RtlStimulusCycle(new Dictionary<string, ulong> { ["clk"] = 0, ["rst"] = rst, ["mode"] = mode, ["a"] = a, ["b"] = b }));
            list.Add(new RtlStimulusCycle(new Dictionary<string, ulong> { ["clk"] = 1, ["rst"] = rst, ["mode"] = mode, ["a"] = a, ["b"] = b }));
        }

        // Reset
        Tick(1, 0, 0, 0);
        // Mode 1 (add) with a > b
        Tick(0, 1, 10, 3);
        if (exerciseAllModes)
        {
            // Mode 0 (bitxor) with a < b, a == b, and bit patterns that distinguish xor vs and/or
            Tick(0, 0, 0x000F, 0x00F0);
            Tick(0, 0, 0x00FF, 0x00FF);
            Tick(0, 0, 5, 5);
            Tick(0, 1, 0, 7);
            // Reset again from non-zero state so reset mutant is killed
            Tick(1, 1, 10, 3);
        }
        return list;
    }

    [Test]
    public void DiscoverMutantsFindsCategoriesAndRespectsExclusions()
    {
        var all = RtlMutationEngine.DiscoverMutants(AluDutIr);
        Assert.That(all.Count, Is.GreaterThanOrEqualTo(10));
        Assert.That(all.Any(m => m.Mutator == RtlMutatorKind.Arithmetic), Is.True);
        Assert.That(all.Any(m => m.Mutator == RtlMutatorKind.Comparison), Is.True);
        Assert.That(all.Any(m => m.Mutator == RtlMutatorKind.Bitwise), Is.True);
        Assert.That(all.Any(m => m.Mutator == RtlMutatorKind.BooleanCondition), Is.True);
        Assert.That(all.Any(m => m.Mutator == RtlMutatorKind.Constant), Is.True);
        Assert.That(all.Any(m => m.Mutator == RtlMutatorKind.Statement), Is.True);

        // Standalone ApplyMutant must produce valid RTL IR for every discovered mutant
        foreach (var m in all)
        {
            string mutated = RtlMutationEngine.ApplyMutant(AluDutIr, m);
            Assert.DoesNotThrow(() => RtlDesign.Parse(mutated), $"Mutant #{m.Id} ({m.Description}) failed IR parse");
        }

        // Excluding Constant & Statement marks them Ignored (Stryker.NET behavior)
        var filtered = RtlMutationEngine.DiscoverMutants(AluDutIr, new RtlMutationConfig
        {
            ExcludedMutators = new HashSet<RtlMutatorKind> { RtlMutatorKind.Constant, RtlMutatorKind.Statement }
        });
        Assert.That(filtered.Where(m => m.Mutator is RtlMutatorKind.Constant or RtlMutatorKind.Statement).All(m => m.Status == RtlMutantStatus.Ignored), Is.True);
        Assert.That(filtered.Any(m => m.Status == RtlMutantStatus.Pending), Is.True);
    }

    [TestCase(RtlTargetLanguage.Cpp, 8)]
    [TestCase(RtlTargetLanguage.Cpp, 1)]
    [TestCase(RtlTargetLanguage.Rust, 4)]
    [TestCase(RtlTargetLanguage.CSharp, 8)]
    public async Task SchemataCampaignKillsMutantsAcrossTargetsAndLanes(RtlTargetLanguage target, int lanes)
    {
        var strongStim = BuildStimulus(exerciseAllModes: true);
        var weakStim = BuildStimulus(exerciseAllModes: false);

        var config = new RtlMutationConfig
        {
            Target = target,
            SimdLanes = lanes,
            StateMode = RtlStateMode.FourState,
            Thresholds = new RtlMutationThresholds(High: 85, Low: 60, Break: 80)
        };

        var strongReport = await RtlMutationEngine.RunSchemataCampaignAsync(AluDutIr, "alu_dut", strongStim, config);
        Assert.That(strongReport.UsedSchemata, Is.True);
        Assert.That(strongReport.TotalValid, Is.GreaterThanOrEqualTo(10));
        Assert.That(strongReport.KilledCount, Is.EqualTo(strongReport.TotalValid), strongReport.FormatConsoleSummary());
        Assert.That(strongReport.MutationScore, Is.EqualTo(100.0));
        Assert.That(strongReport.PassedBreakThreshold, Is.True);
        Assert.That(strongReport.ThresholdBand, Is.EqualTo("High"));

        // Verify Stryker JSON schema v1 output
        using var doc = JsonDocument.Parse(strongReport.ToStrykerJson());
        Assert.That(doc.RootElement.GetProperty("schemaVersion").GetString(), Is.EqualTo("1"));
        Assert.That(doc.RootElement.GetProperty("metrics").GetProperty("mutationScore").GetDouble(), Is.EqualTo(100.0));
        Assert.That(doc.RootElement.GetProperty("files").GetProperty("alu_dut").GetProperty("mutants").GetArrayLength(), Is.EqualTo(strongReport.Mutants.Count));

        // Weak stimulus (never exercises mode==0 bitxor branch) must leave bitwise mutants Survived!
        if (target == RtlTargetLanguage.Cpp && lanes == 8)
        {
            var weakReport = await RtlMutationEngine.RunSchemataCampaignAsync(AluDutIr, "alu_dut", weakStim, config);
            Assert.That(weakReport.SurvivedCount, Is.GreaterThan(0), "Weak stimulus should leave untested branch mutants survived");
            Assert.That(weakReport.MutationScore, Is.LessThan(100.0));
            Assert.That(weakReport.Mutants.Any(m => m.Mutator == RtlMutatorKind.Bitwise && m.Status == RtlMutantStatus.Survived), Is.True);
        }
    }

    [Test]
    public async Task CustomCampaignSupportsConcurrencyAndTimeouts()
    {
        var config = new RtlMutationConfig
        {
            TimeoutMs = 150,
            Concurrency = 2,
            Thresholds = new RtlMutationThresholds(High: 80, Low: 60, Break: 50)
        };
        var report = await RtlMutationEngine.RunCustomCampaignAsync(
            AluDutIr,
            "alu_dut",
            async (mutant, _, ct) =>
            {
                if (mutant.Id == 1)
                {
                    await Task.Delay(5000, ct); // triggers Timeout
                    return (RtlMutantStatus.Survived, null);
                }
                return mutant.Id % 2 == 0
                    ? (RtlMutantStatus.Killed, "assertion failed")
                    : (RtlMutantStatus.Survived, "passed");
            },
            config);

        Assert.That(report.TimeoutCount, Is.EqualTo(1));
        Assert.That(report.KilledCount, Is.GreaterThan(0));
        Assert.That(report.SurvivedCount, Is.GreaterThan(0));
        Assert.That(report.TotalDetected, Is.EqualTo(report.KilledCount + report.TimeoutCount));
    }

    [Test]
    public async Task CliRtlMutateEnforcesThresholdBreakGateAndWritesStrykerReport()
    {
        string dir = Path.Combine(Path.GetTempPath(), $"velosim-cli-mutate-{Guid.NewGuid():N}");
        Directory.CreateDirectory(dir);
        try
        {
            string irPath = Path.Combine(dir, "alu_dut.rtl.json");
            string weakStimPath = Path.Combine(dir, "weak.json");
            string strongStimPath = Path.Combine(dir, "strong.json");
            string reportPath = Path.Combine(dir, "mutation-report.json");
            await File.WriteAllTextAsync(irPath, AluDutIr);
            await File.WriteAllTextAsync(weakStimPath, JsonSerializer.Serialize(BuildStimulus(false).Select(c => c.Inputs)));
            await File.WriteAllTextAsync(strongStimPath, JsonSerializer.Serialize(BuildStimulus(true).Select(c => c.Inputs)));

            // Weak stimulus with --threshold-break 95 must fail with exit code 1 (Stryker CI gate)
            var weakOut = new StringWriter();
            var weakErr = new StringWriter();
            int weakCode = await ToolCli.RunAsync(
                ["rtl-mutate", irPath, "--top", "alu_dut", "--stimulus", weakStimPath, "--lanes", "8", "--threshold-break", "95", "--output-report", reportPath],
                weakOut, weakErr);
            Assert.That(weakCode, Is.EqualTo(1), weakErr.ToString());
            Assert.That(File.Exists(reportPath), Is.True);
            Assert.That(weakOut.ToString(), Does.Contain("Threshold Gate: FAIL"));

            // Strong stimulus with --threshold-break 95 must pass with exit code 0
            var strongOut = new StringWriter();
            var strongErr = new StringWriter();
            int strongCode = await ToolCli.RunAsync(
                ["rtl-mutate", irPath, "--top", "alu_dut", "--stimulus", strongStimPath, "--lanes", "8", "--threshold-break", "95", "--exclude", "Constant"],
                strongOut, strongErr);
            Assert.That(strongCode, Is.EqualTo(0), strongErr.ToString());
            Assert.That(strongOut.ToString(), Does.Contain("Threshold Gate: PASS"));
            Assert.That(strongOut.ToString(), Does.Contain("Ignored: 1"));
        }
        finally
        {
            try { if (Directory.Exists(dir)) Directory.Delete(dir, recursive: true); } catch { }
        }
    }
}
