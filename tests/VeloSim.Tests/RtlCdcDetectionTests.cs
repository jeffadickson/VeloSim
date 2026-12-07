using System.Text.Json;
using NUnit.Framework;

namespace VeloSim.Tests;

[TestFixture]
public sealed class RtlCdcDetectionTests
{
    [Test]
    public void ControlPathCdcInIfCaseAndTargetIndexIsDetected()
    {
        string ir = """
            {
              "format": "velosim.rtl.v1",
              "signals": [
                {"name": "clk_a", "width": 1, "direction": "input"},
                {"name": "clk_b", "width": 1, "direction": "input"},
                {"name": "in_en", "width": 1, "direction": "input"},
                {"name": "in_sel", "width": 2, "direction": "input"},
                {"name": "in_data", "width": 8, "direction": "input"},
                {"name": "en_a", "width": 1, "direction": "internal"},
                {"name": "sel_a", "width": 2, "direction": "internal"},
                {"name": "q_if_b", "width": 8, "direction": "output"},
                {"name": "q_case_b", "width": 8, "direction": "output"}
              ],
              "memories": [],
              "continuous": [],
              "clock": "clk_a",
              "body": {
                "kind": "parallel",
                "items": [
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_a", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "en_a"}, "value": {"kind": "ref", "name": "in_en"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "sel_a"}, "value": {"kind": "ref", "name": "in_sel"}}
                      ]
                    }
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_b", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {
                          "kind": "if",
                          "condition": {"kind": "ref", "name": "en_a"},
                          "then": {"kind": "nba", "target": {"kind": "ref", "name": "q_if_b"}, "value": {"kind": "ref", "name": "in_data"}}
                        },
                        {
                          "kind": "case",
                          "value": {"kind": "ref", "name": "sel_a"},
                          "items": [
                            {"match": {"kind": "const", "bits": "01"}, "body": {"kind": "nba", "target": {"kind": "ref", "name": "q_case_b"}, "value": {"kind": "ref", "name": "in_data"}}},
                            {"match": null, "body": {"kind": "nba", "target": {"kind": "ref", "name": "q_case_b"}, "value": {"kind": "const", "bits": "00000000"}}}
                          ]
                        }
                      ]
                    }
                  }
                ]
              }
            }
            """;

        var report = RtlLinter.LintJson(ir, LintOptions.Default);
        var cdcDiags = report.Diagnostics.Where(d => d.Code == "CDCUNSYNC").ToList();

        Assert.That(cdcDiags.Any(d => d.Location?.Signal == "q_if_b" && d.Message.Contains("Control-path CDC")), Is.True, report.FormatText());
        Assert.That(cdcDiags.Any(d => d.Location?.Signal == "q_case_b" && d.Message.Contains("Control-path CDC")), Is.True, report.FormatText());
    }

    [Test]
    public void ShiftRegisterAndBitIndexedSynchronizersRecognizedAndUnsafeTapFlagged()
    {
        // Clean 2-FF concat shift-register, 3-FF bit-indexed shift-register, and an unsafe tapped shift-register
        string ir = """
            {
              "format": "velosim.rtl.v1",
              "signals": [
                {"name": "clk_a", "width": 1, "direction": "input"},
                {"name": "clk_b", "width": 1, "direction": "input"},
                {"name": "rst_b", "width": 1, "direction": "input"},
                {"name": "in_a", "width": 1, "direction": "input"},
                {"name": "in_b", "width": 1, "direction": "input"},
                {"name": "in_c", "width": 1, "direction": "input"},
                {"name": "src_a", "width": 1, "direction": "internal"},
                {"name": "src_b", "width": 1, "direction": "internal"},
                {"name": "src_c", "width": 1, "direction": "internal"},
                {"name": "sr_ok", "width": 2, "direction": "internal"},
                {"name": "sr_idx_ok", "width": 3, "direction": "internal"},
                {"name": "sr_bad_tap", "width": 2, "direction": "internal"},
                {"name": "out_ok", "width": 1, "direction": "output"},
                {"name": "out_idx_ok", "width": 1, "direction": "output"},
                {"name": "out_bad", "width": 1, "direction": "output"}
              ],
              "memories": [],
              "continuous": [],
              "clock": "clk_a",
              "body": {
                "kind": "parallel",
                "items": [
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_a", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "src_a"}, "value": {"kind": "ref", "name": "in_a"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "src_b"}, "value": {"kind": "ref", "name": "in_b"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "src_c"}, "value": {"kind": "ref", "name": "in_c"}}
                      ]
                    }
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_b", "edge": "posedge"}, {"signal": "rst_b", "edge": "posedge"}],
                    "body": {
                      "kind": "if",
                      "condition": {"kind": "ref", "name": "rst_b"},
                      "then": {
                        "kind": "block",
                        "items": [
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_ok"}, "value": {"kind": "const", "bits": "00"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_idx_ok"}, "value": {"kind": "const", "bits": "000"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_bad_tap"}, "value": {"kind": "const", "bits": "00"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out_ok"}, "value": {"kind": "const", "bits": "0"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out_idx_ok"}, "value": {"kind": "const", "bits": "0"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out_bad"}, "value": {"kind": "const", "bits": "0"}}
                        ]
                      },
                      "else": {
                        "kind": "block",
                        "items": [
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_ok"}, "value": {"kind": "concat", "args": [{"kind": "bitselect", "value": {"kind": "ref", "name": "sr_ok"}, "index": {"kind": "const", "bits": "0"}}, {"kind": "ref", "name": "src_a"}]}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out_ok"}, "value": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_ok"}, "index": {"kind": "const", "bits": "1"}}},
                          {"kind": "nba", "target": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_idx_ok"}, "index": {"kind": "const", "bits": "0"}}, "value": {"kind": "ref", "name": "src_b"}},
                          {"kind": "nba", "target": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_idx_ok"}, "index": {"kind": "const", "bits": "1"}}, "value": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_idx_ok"}, "index": {"kind": "const", "bits": "0"}}},
                          {"kind": "nba", "target": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_idx_ok"}, "index": {"kind": "const", "bits": "10"}}, "value": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_idx_ok"}, "index": {"kind": "const", "bits": "1"}}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out_idx_ok"}, "value": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_idx_ok"}, "index": {"kind": "const", "bits": "10"}}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_bad_tap"}, "value": {"kind": "concat", "args": [{"kind": "bitselect", "value": {"kind": "ref", "name": "sr_bad_tap"}, "index": {"kind": "const", "bits": "0"}}, {"kind": "ref", "name": "src_c"}]}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out_bad"}, "value": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_bad_tap"}, "index": {"kind": "const", "bits": "0"}}}
                        ]
                      }
                    }
                  }
                ]
              }
            }
            """;

        var report = RtlLinter.LintJson(ir, LintOptions.Default);
        Assert.That(report.Cdc, Is.Not.Null);

        var okCrossing = report.Cdc!.Crossings.Single(c => c.SourceSignal == "src_a" && c.DestinationSignal == "sr_ok");
        Assert.That(okCrossing.Synchronized, Is.True);
        Assert.That(okCrossing.SynchronizerStages, Is.EqualTo(2));

        var idxCrossing = report.Cdc.Crossings.Single(c => c.SourceSignal == "src_b" && c.DestinationSignal == "sr_idx_ok");
        Assert.That(idxCrossing.Synchronized, Is.True);
        Assert.That(idxCrossing.SynchronizerStages, Is.EqualTo(3));

        var badCrossing = report.Cdc.Crossings.Single(c => c.SourceSignal == "src_c" && c.DestinationSignal == "sr_bad_tap");
        Assert.That(badCrossing.Synchronized, Is.False);
        Assert.That(badCrossing.SynchronizerStages, Is.EqualTo(1));

        var cdcDiags = report.Diagnostics.Where(d => d.Code == "CDCUNSYNC").ToList();
        Assert.That(cdcDiags.Any(d => d.Location?.Signal == "sr_ok"), Is.False, report.FormatText());
        Assert.That(cdcDiags.Any(d => d.Location?.Signal == "sr_idx_ok"), Is.False, report.FormatText());
        Assert.That(cdcDiags.Any(d => d.Location?.Signal == "sr_bad_tap" && d.Message.Contains("Metastable intermediate stage")), Is.True, report.FormatText());

        // With min_sync_stages = 3, the 2-FF shift register sr_ok is flagged as insufficient depth while 3-FF sr_idx_ok still passes!
        var cfg3 = LintConfig.Parse("""{"schema":"velosim.lint.config.v1","params":{"min_sync_stages":3}}""");
        var report3 = RtlLinter.LintJson(ir, new LintOptions(Config: cfg3));
        var cdcDiags3 = report3.Diagnostics.Where(d => d.Code == "CDCUNSYNC").ToList();
        Assert.That(cdcDiags3.Any(d => d.Location?.Signal == "sr_ok" && d.Message.Contains("Insufficient synchronizer depth (2 stage(s), minimum required is 3)")), Is.True, report3.FormatText());
        Assert.That(cdcDiags3.Any(d => d.Location?.Signal == "sr_idx_ok"), Is.False, report3.FormatText());
    }

    [Test]
    public void CdcReconvergenceAndFanoutAreDetectedWithoutFalsePositivesAcrossDistinctSourceDomains()
    {
        string ir = """
            {
              "format": "velosim.rtl.v1",
              "signals": [
                {"name": "clk_a", "width": 1, "direction": "input"},
                {"name": "clk_b", "width": 1, "direction": "input"},
                {"name": "clk_c", "width": 1, "direction": "input"},
                {"name": "in1", "width": 1, "direction": "input"},
                {"name": "in2", "width": 1, "direction": "input"},
                {"name": "in3", "width": 1, "direction": "input"},
                {"name": "a1", "width": 1, "direction": "internal"},
                {"name": "a2", "width": 1, "direction": "internal"},
                {"name": "c1", "width": 1, "direction": "internal"},
                {"name": "a1_s1", "width": 1, "direction": "internal"},
                {"name": "a1_s2", "width": 1, "direction": "internal"},
                {"name": "a1_dup1", "width": 1, "direction": "internal"},
                {"name": "a1_dup2", "width": 1, "direction": "internal"},
                {"name": "a2_s1", "width": 1, "direction": "internal"},
                {"name": "a2_s2", "width": 1, "direction": "internal"},
                {"name": "c1_s1", "width": 1, "direction": "internal"},
                {"name": "c1_s2", "width": 1, "direction": "internal"},
                {"name": "reconv_out", "width": 1, "direction": "output"},
                {"name": "distinct_src_out", "width": 1, "direction": "output"},
                {"name": "dup_out", "width": 1, "direction": "output"}
              ],
              "memories": [],
              "continuous": [],
              "clock": "clk_a",
              "body": {
                "kind": "parallel",
                "items": [
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_a", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "a1"}, "value": {"kind": "ref", "name": "in1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a2"}, "value": {"kind": "ref", "name": "in2"}}
                      ]
                    }
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_c", "edge": "posedge"}],
                    "body": {"kind": "nba", "target": {"kind": "ref", "name": "c1"}, "value": {"kind": "ref", "name": "in3"}}
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_b", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "a1_s1"}, "value": {"kind": "ref", "name": "a1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a1_s2"}, "value": {"kind": "ref", "name": "a1_s1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a1_dup1"}, "value": {"kind": "ref", "name": "a1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a1_dup2"}, "value": {"kind": "ref", "name": "a1_dup1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a2_s1"}, "value": {"kind": "ref", "name": "a2"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a2_s2"}, "value": {"kind": "ref", "name": "a2_s1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "c1_s1"}, "value": {"kind": "ref", "name": "c1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "c1_s2"}, "value": {"kind": "ref", "name": "c1_s1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "reconv_out"}, "value": {"kind": "bitand", "args": [{"kind": "ref", "name": "a1_s2"}, {"kind": "ref", "name": "a2_s2"}]}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "distinct_src_out"}, "value": {"kind": "bitand", "args": [{"kind": "ref", "name": "a1_s2"}, {"kind": "ref", "name": "c1_s2"}]}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "dup_out"}, "value": {"kind": "ref", "name": "a1_dup2"}}
                      ]
                    }
                  }
                ]
              }
            }
            """;

        var report = RtlLinter.LintJson(ir, LintOptions.Default);

        // No CDCUNSYNC because every crossing has a 2-FF synchronizer
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCUNSYNC"), Is.False, report.FormatText());

        // CDCRECONV fires on reconv_out (a1_s2 & a2_s2 both originate from clk_a)
        var reconv = report.Diagnostics.Where(d => d.Code == "CDCRECONV").ToList();
        Assert.That(reconv.Any(d => d.Location?.Signal == "reconv_out"), Is.True, report.FormatText());
        // Does NOT fire on distinct_src_out (a1_s2 is from clk_a, c1_s2 is from clk_c)
        Assert.That(reconv.Any(d => d.Location?.Signal == "distinct_src_out"), Is.False, report.FormatText());

        // CDCFANOUT fires on a1 (fans out to a1_s1 and a1_dup1 in clk_b)
        var fanout = report.Diagnostics.Where(d => d.Code == "CDCFANOUT").ToList();
        Assert.That(fanout.Any(d => d.Location?.Signal == "a1"), Is.True, report.FormatText());
        Assert.That(fanout.Any(d => d.Location?.Signal == "a2"), Is.False, report.FormatText());
    }

    [Test]
    public void MultiClockDriverMixedEdgeAndCrossDomainMemoryAreDetected()
    {
        string ir = """
            {
              "format": "velosim.rtl.v1",
              "signals": [
                {"name": "clk_a", "width": 1, "direction": "input"},
                {"name": "clk_b", "width": 1, "direction": "input"},
                {"name": "waddr", "width": 4, "direction": "input"},
                {"name": "raddr", "width": 4, "direction": "input"},
                {"name": "wdata", "width": 32, "direction": "input"},
                {"name": "rdata", "width": 32, "direction": "output"},
                {"name": "shared_reg", "width": 8, "direction": "output"},
                {"name": "pos_q", "width": 8, "direction": "internal"},
                {"name": "neg_q", "width": 8, "direction": "output"}
              ],
              "memories": [
                {"name": "dpram", "width": 32, "depth": 16}
              ],
              "continuous": [],
              "clock": "clk_a",
              "body": {
                "kind": "parallel",
                "items": [
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_a", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "index", "name": "dpram", "index": {"kind": "ref", "name": "waddr"}}, "value": {"kind": "ref", "name": "wdata"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "shared_reg"}, "value": {"kind": "const", "bits": "00000001"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "pos_q"}, "value": {"kind": "const", "bits": "10101010"}}
                      ]
                    }
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_a", "edge": "negedge"}],
                    "body": {
                      "kind": "nba",
                      "target": {"kind": "ref", "name": "neg_q"},
                      "value": {"kind": "ref", "name": "pos_q"}
                    }
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_b", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "rdata"}, "value": {"kind": "index", "name": "dpram", "index": {"kind": "ref", "name": "raddr"}}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "shared_reg"}, "value": {"kind": "const", "bits": "00000010"}}
                      ]
                    }
                  }
                ]
              }
            }
            """;

        var report = RtlLinter.LintJson(ir, LintOptions.All);
        Assert.That(report.Cdc, Is.Not.Null);

        // Multi-clock driver detected on shared_reg
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCMULTICLK" && d.Location?.Signal == "shared_reg"), Is.True, report.FormatText());

        // Mixed-edge half-cycle crossing detected on neg_q under -Wall
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCMIXEDGE" && d.Location?.Signal == "neg_q"), Is.True, report.FormatText());

        // Cross-domain memory access reports accurate 32-bit width (not 1-bit!)
        var memCrossing = report.Cdc!.Crossings.Single(c => c.SourceSignal == "dpram" && c.DestinationSignal == "rdata");
        Assert.That(memCrossing.Width, Is.EqualTo(32));
        Assert.That(memCrossing.Synchronized, Is.False);
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCUNSYNC" && d.Location?.Signal == "rdata" && d.Message.Contains("32-bit cross-domain memory")), Is.True, report.FormatText());

        // SVA generation handles CDC_EDGE cleanly without falling into RDC
        string sva = report.Cdc.GenerateSvaAssertions("mixed_test");
        Assert.That(sva, Does.Contain("[VELOSIM-CDC-EDGE]"));
        Assert.That(sva, Does.Contain("@(negedge clk_a)"));
        Assert.That(sva, Does.Not.Contain("[VELOSIM-RDC]"));
    }

    [Test]
    public async Task SlangLinterAutoLowersAndRunsCdcDetectionWithoutExplicitTop()
    {
        // Minimal slang elaborated AST JSON for a 2-clock module with an unsynchronized crossing
        const string dualClkAst = """
            {
              "design": {
                "kind": "Root",
                "members": [
                  {
                    "kind": "Instance",
                    "name": "cdc_top",
                    "body": {
                      "name": "cdc_top",
                      "members": [
                        {"kind": "Port", "name": "clk_a", "direction": "In"},
                        {"kind": "Port", "name": "clk_b", "direction": "In"},
                        {"kind": "Port", "name": "din", "direction": "In"},
                        {"kind": "Port", "name": "dout", "direction": "Out"},
                        {"kind": "Variable", "name": "clk_a", "type": "logic"},
                        {"kind": "Variable", "name": "clk_b", "type": "logic"},
                        {"kind": "Variable", "name": "din", "type": "logic"},
                        {"kind": "Variable", "name": "q_a", "type": "logic"},
                        {"kind": "Variable", "name": "dout", "type": "logic"},
                        {
                          "kind": "ProceduralBlock",
                          "procedureKind": "AlwaysFF",
                          "body": {
                            "kind": "Timed",
                            "timing": {"kind": "SignalEvent", "edge": "PosEdge", "expr": {"kind": "NamedValue", "symbol": "1 clk_a"}},
                            "stmt": {
                              "kind": "ExpressionStatement",
                              "expr": {
                                "kind": "Assignment",
                                "isNonBlocking": true,
                                "left": {"kind": "NamedValue", "symbol": "2 q_a"},
                                "right": {"kind": "NamedValue", "symbol": "3 din"}
                              }
                            }
                          }
                        },
                        {
                          "kind": "ProceduralBlock",
                          "procedureKind": "AlwaysFF",
                          "body": {
                            "kind": "Timed",
                            "timing": {"kind": "SignalEvent", "edge": "PosEdge", "expr": {"kind": "NamedValue", "symbol": "4 clk_b"}},
                            "stmt": {
                              "kind": "ExpressionStatement",
                              "expr": {
                                "kind": "Assignment",
                                "isNonBlocking": true,
                                "left": {"kind": "NamedValue", "symbol": "5 dout"},
                                "right": {"kind": "NamedValue", "symbol": "2 q_a"}
                              }
                            }
                          }
                        }
                      ]
                    }
                  }
                ]
              }
            }
            """;

        var runner = new InlineFakeRunner((_, args, _) =>
        {
            int astIdx = args.ToList().IndexOf("--ast-json");
            Assert.That(astIdx, Is.GreaterThanOrEqualTo(0), "SlangLinter should emit --ast-json even when --top is omitted");
            File.WriteAllText(args[astIdx + 1], dualClkAst);
            return new ProcessResult(0, "", "");
        });

        var linter = new SlangLinter(runner);
        var report = await linter.LintSystemVerilogAsync(["cdc_top.sv"], LintOptions.Default, top: null, slangExecutable: "/fake/slang");

        Assert.That(report.Cdc, Is.Not.Null);
        Assert.That(report.Cdc!.ClockDomains.Select(d => d.ClockSignal), Is.EquivalentTo(new[] { "clk_a", "clk_b" }));
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCUNSYNC" && d.Location?.Signal == "dout"), Is.True, report.FormatText());
    }

    [Test]
    public void TargetIndexControlPathResettable2FfMsbShiftRegCombReconvAndProfilesWork()
    {
        // Tests:
        // - Target-index CDC: mem[idx_a] <= wdata_b (idx_a from clk_a indexes write in clk_b) -> CDCUNSYNC control-path
        // - Resettable separate-flop 2-FF sync: if (rst_b) ... else { r_s1 <= a1; r_s2 <= r_s1; } -> synchronized!
        // - MSB-in 2-FF shift-reg: sr_msb <= {a2, sr_msb[1]}; read sr_msb[0] -> synchronized!
        // - Nested-concat 3-FF shift-reg: sr3 <= {sr3[1], sr3[0], a3}; read sr3[2] -> synchronized (3 stages)!
        // - Combinational output reconvergence: assign comb_reconv_out = r_s2 ^ sr_msb[0] -> CDCRECONV!
        string ir = """
            {
              "format": "velosim.rtl.v1",
              "signals": [
                {"name": "clk_a", "width": 1, "direction": "input"},
                {"name": "clk_b", "width": 1, "direction": "input"},
                {"name": "rst_b", "width": 1, "direction": "input"},
                {"name": "in_a1", "width": 1, "direction": "input"},
                {"name": "in_a2", "width": 1, "direction": "input"},
                {"name": "in_a3", "width": 1, "direction": "input"},
                {"name": "in_idx", "width": 2, "direction": "input"},
                {"name": "wdata_b", "width": 8, "direction": "input"},
                {"name": "a1", "width": 1, "direction": "internal"},
                {"name": "a2", "width": 1, "direction": "internal"},
                {"name": "a3", "width": 1, "direction": "internal"},
                {"name": "idx_a", "width": 2, "direction": "internal"},
                {"name": "r_s1", "width": 1, "direction": "internal"},
                {"name": "r_s2", "width": 1, "direction": "internal"},
                {"name": "sr_msb", "width": 2, "direction": "internal"},
                {"name": "sr3", "width": 3, "direction": "internal"},
                {"name": "out3", "width": 1, "direction": "output"},
                {"name": "comb_reconv_out", "width": 1, "direction": "output"}
              ],
              "memories": [
                {"name": "buf", "width": 8, "depth": 4}
              ],
              "continuous": [
                {
                  "target": {"kind": "ref", "name": "comb_reconv_out"},
                  "value": {"kind": "bitxor", "args": [{"kind": "ref", "name": "r_s2"}, {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_msb"}, "index": {"kind": "const", "bits": "0"}}]}
                }
              ],
              "clock": "clk_a",
              "body": {
                "kind": "parallel",
                "items": [
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_a", "edge": "posedge"}],
                    "body": {
                      "kind": "block",
                      "items": [
                        {"kind": "nba", "target": {"kind": "ref", "name": "a1"}, "value": {"kind": "ref", "name": "in_a1"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a2"}, "value": {"kind": "ref", "name": "in_a2"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "a3"}, "value": {"kind": "ref", "name": "in_a3"}},
                        {"kind": "nba", "target": {"kind": "ref", "name": "idx_a"}, "value": {"kind": "ref", "name": "in_idx"}}
                      ]
                    }
                  },
                  {
                    "kind": "process",
                    "events": [{"signal": "clk_b", "edge": "posedge"}, {"signal": "rst_b", "edge": "posedge"}],
                    "body": {
                      "kind": "if",
                      "condition": {"kind": "ref", "name": "rst_b"},
                      "then": {
                        "kind": "block",
                        "items": [
                          {"kind": "nba", "target": {"kind": "ref", "name": "r_s1"}, "value": {"kind": "const", "bits": "0"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "r_s2"}, "value": {"kind": "const", "bits": "0"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_msb"}, "value": {"kind": "const", "bits": "00"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr3"}, "value": {"kind": "const", "bits": "000"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out3"}, "value": {"kind": "const", "bits": "0"}}
                        ]
                      },
                      "else": {
                        "kind": "block",
                        "items": [
                          {"kind": "nba", "target": {"kind": "ref", "name": "r_s1"}, "value": {"kind": "ref", "name": "a1"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "r_s2"}, "value": {"kind": "ref", "name": "r_s1"}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr_msb"}, "value": {"kind": "concat", "args": [{"kind": "ref", "name": "a2"}, {"kind": "bitselect", "value": {"kind": "ref", "name": "sr_msb"}, "index": {"kind": "const", "bits": "1"}}]}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "sr3"}, "value": {"kind": "concat", "args": [{"kind": "concat", "args": [{"kind": "bitselect", "value": {"kind": "ref", "name": "sr3"}, "index": {"kind": "const", "bits": "1"}}, {"kind": "bitselect", "value": {"kind": "ref", "name": "sr3"}, "index": {"kind": "const", "bits": "0"}}]}, {"kind": "ref", "name": "a3"}]}},
                          {"kind": "nba", "target": {"kind": "ref", "name": "out3"}, "value": {"kind": "bitselect", "value": {"kind": "ref", "name": "sr3"}, "index": {"kind": "const", "bits": "10"}}},
                          {"kind": "nba", "target": {"kind": "index", "name": "buf", "index": {"kind": "ref", "name": "idx_a"}}, "value": {"kind": "ref", "name": "wdata_b"}}
                        ]
                      }
                    }
                  }
                ]
              }
            }
            """;

        var report = RtlLinter.LintJson(ir, LintOptions.Default);
        Assert.That(report.Cdc, Is.Not.Null);

        // Resettable 2-FF, MSB-in 2-FF, and nested-concat 3-FF are all recognized as synchronized
        Assert.That(report.Cdc!.Crossings.Single(c => c.SourceSignal == "a1" && c.DestinationSignal == "r_s1").Synchronized, Is.True);
        Assert.That(report.Cdc.Crossings.Single(c => c.SourceSignal == "a2" && c.DestinationSignal == "sr_msb").Synchronized, Is.True);
        var sr3X = report.Cdc.Crossings.Single(c => c.SourceSignal == "a3" && c.DestinationSignal == "sr3");
        Assert.That(sr3X.Synchronized, Is.True);
        Assert.That(sr3X.SynchronizerStages, Is.EqualTo(3));

        // Target-index CDC on buf[idx_a] triggers CDCUNSYNC control-path
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCUNSYNC" && d.Location?.Signal == "buf" && d.Message.Contains("Control-path CDC")), Is.True, report.FormatText());

        // Combinational primary output reconvergence triggers CDCRECONV
        Assert.That(report.Diagnostics.Any(d => d.Code == "CDCRECONV" && d.Location?.Signal == "comb_reconv_out"), Is.True, report.FormatText());

        // Under DO-254 profile, CDCRECONV is promoted to Error
        var do254 = RtlLinter.LintJson(ir, new LintOptions(Profile: LintProfile.Do254));
        var reconvDiag = do254.Diagnostics.Single(d => d.Code == "CDCRECONV" && d.Location?.Signal == "comb_reconv_out");
        Assert.That(reconvDiag.Severity, Is.EqualTo(LintSeverity.Error));
    }

    private sealed class InlineFakeRunner(Func<string, IReadOnlyList<string>, string, ProcessResult> handler) : IProcessRunner
    {
        public Task<ProcessResult> RunAsync(string executable, IReadOnlyList<string> arguments, string workingDirectory, TimeSpan timeout, CancellationToken cancellationToken = default) =>
            Task.FromResult(handler(executable, arguments, workingDirectory));
    }
}
