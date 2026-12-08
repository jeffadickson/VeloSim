using NUnit.Framework;
using System.Text.Json;

namespace VeloSim.Tests;

public class PipelineTests
{
    private static string Normalized
    {
        get
        {
            var dir = new DirectoryInfo(TestRepository.Root);
            while (dir is not null && !File.Exists(Path.Combine(dir.FullName, "examples", "counter.normalized.json"))) dir = dir.Parent;
            return File.ReadAllText(Path.Combine(dir!.FullName, "examples", "counter.normalized.json"));
        }
    }
    private sealed class FakeRunner(Func<string, IReadOnlyList<string>, string, ProcessResult> action) : IProcessRunner
    {
        public Task<ProcessResult> RunAsync(string executable, IReadOnlyList<string> arguments, string workingDirectory, TimeSpan timeout, CancellationToken cancellationToken = default) => Task.FromResult(action(executable, arguments, workingDirectory));
    }
    private static FakeRunner PipelineRunner() => new((exe, args, cwd) =>
    {
        if (exe == "surelog-test") { File.WriteAllText(Path.Combine(cwd, "surelog.uhdm"), "binary"); }
        else { Assert.That(exe, Is.EqualTo("normalize-test")); Assert.That(args[2], Is.EqualTo("counter")); File.WriteAllText(args[1], Normalized); }
        return new(0, "", "");
    });
    [Test] public async Task PipelineLowersNormalizerOutputAndRefusesStaleResults()
    {
        var dir = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
        try
        {
            var pipeline = new DesignPipeline(PipelineRunner());
            var path = await pipeline.CompileAsync(["counter.sv"], "counter", dir, "surelog-test", "normalize-test");
            Assert.That(IrDesign.Parse(File.ReadAllText(path)).Signals[2].Initial.XMask, Is.EqualTo(255));
            Assert.ThrowsAsync<IOException>(async () => await pipeline.CompileAsync(["counter.sv"], "counter", dir));
        }
        finally { Directory.Delete(dir, true); }
    }
    [Test] public async Task SlangElaboratorParsesDesignAndCleansTemporaryDirectory()
    {
        string? directory = null;
        var frontend = new SlangFrontend(new FakeRunner((exe, args, cwd) =>
        {
            directory = cwd; Assert.That(args, Does.Contain("--top"));
            File.WriteAllText(args[args.ToList().IndexOf("--ast-json") + 1], """{"design":{"kind":"Root","members":[{"kind":"Instance","name":"counter"},{"kind":"Package","name":"ignored"}]}}""");
            return new(0, "", "");
        }));
        using var document = await frontend.CompileAsync(["input.sv"], "counter");
        Assert.That(SlangFrontend.Summarize(document.RootElement).TopInstances, Is.EqualTo(new[] { "counter" }));
        Assert.That(Directory.Exists(directory), Is.False);
        using var bad = JsonDocument.Parse("{}"); Assert.Throws<IrValidationException>(() => SlangFrontend.Summarize(bad.RootElement));
    }
    [Test] public async Task CompileCliWritesValidatedIrAndReportsMissingArguments()
    {
        var dir = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
        try
        {
            var output = new StringWriter(); var error = new StringWriter();
            Assert.That(await ToolCli.RunAsync(["compile", "counter.sv", "--top", "counter", "--output-dir", dir, "--surelog", "surelog-test", "--normalizer", "normalize-test"], output, error, PipelineRunner()), Is.Zero, error.ToString());
            Assert.That(File.Exists(output.ToString().Trim()), Is.True);
            Assert.That(await ToolCli.RunAsync(["compile", "counter.sv", "--threads", "no"], output, error), Is.EqualTo(1));
        }
        finally { if (Directory.Exists(dir)) Directory.Delete(dir, true); }
    }
    private static FakeRunner FrontendRunner(string normalizedForVfe, List<string>? log = null) => new((exe, args, cwd) =>
    {
        if (log is not null) lock (log) log.Add(exe);
        if (exe == "surelog-test") File.WriteAllText(Path.Combine(cwd, "surelog.uhdm"), "binary");
        else if (exe == "vfe-test") File.WriteAllText(args[args.ToList().IndexOf("--uhdm") + 1], "binary");
        else { Assert.That(exe, Is.EqualTo("normalize-test")); File.WriteAllText(args[1], args[0].EndsWith("vfe.uhdm", StringComparison.Ordinal) ? normalizedForVfe : Normalized); }
        return new(0, "", "");
    });
    [Test] public void FrontendModeParsingAcceptsKnownNamesAndRejectsOthers()
    {
        Assert.That(DesignPipeline.ParseFrontendMode("surelog"), Is.EqualTo(FrontendMode.Surelog));
        Assert.That(DesignPipeline.ParseFrontendMode("VFE"), Is.EqualTo(FrontendMode.Vfe));
        Assert.That(DesignPipeline.ParseFrontendMode("parallel"), Is.EqualTo(FrontendMode.Parallel));
        Assert.That(DesignPipeline.ParseFrontendMode("dual"), Is.EqualTo(FrontendMode.Parallel));
        Assert.Throws<ArgumentException>(() => DesignPipeline.ParseFrontendMode("bogus"));
    }
    [Test] public async Task VfeFrontendValidatesArgumentsAndRefusesStaleOrFailedRuns()
    {
        var dir = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
        try
        {
            var frontend = new VfeFrontend(FrontendRunner(Normalized));
            Assert.ThrowsAsync<ArgumentException>(async () => await frontend.ElaborateAsync([], dir));
            Assert.ThrowsAsync<ArgumentException>(async () => await frontend.ElaborateAsync(["a.sv"], dir, defines: ["bad define"]));
            Assert.ThrowsAsync<ArgumentException>(async () => await frontend.ElaborateAsync(["a.sv"], dir, top: " "));
            var ok = await frontend.ElaborateAsync(["a.sv"], dir, "counter", "vfe-test", ["inc"], ["X=1"]);
            Assert.That(ok.Arguments, Does.Contain("--top").And.Contain("-I").And.Contain("-D"));
            Assert.That(File.Exists(ok.UhdmPath), Is.True);
            Assert.ThrowsAsync<IOException>(async () => await frontend.ElaborateAsync(["a.sv"], dir, executable: "vfe-test"));
            var failing = new VfeFrontend(new FakeRunner((_, _, _) => new(3, "", "boom")));
            Assert.ThrowsAsync<InvalidOperationException>(async () => await failing.ElaborateAsync(["a.sv"], Path.Combine(dir, "f")));
            var silent = new VfeFrontend(new FakeRunner((_, _, _) => new(0, "", "")));
            Assert.ThrowsAsync<IOException>(async () => await silent.ElaborateAsync(["a.sv"], Path.Combine(dir, "s")));
        }
        finally { if (Directory.Exists(dir)) Directory.Delete(dir, true); }
    }
    [Test] public async Task VfeAndParallelModesLowerMatchingDesignsAndFlagDivergence()
    {
        var root = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
        try
        {
            var vfeCalls = new List<string>();
            var vfeOnly = await new DesignPipeline(FrontendRunner(Normalized, vfeCalls)).CompileAsync(["counter.sv"], "counter", Path.Combine(root, "vfe"), "surelog-test", "normalize-test", frontend: FrontendMode.Vfe, vfe: "vfe-test");
            Assert.That(IrDesign.Parse(File.ReadAllText(vfeOnly)).Signals[2].Initial.XMask, Is.EqualTo(255));
            Assert.That(vfeCalls, Does.Not.Contain("surelog-test"));
            var parallelCalls = new List<string>();
            var both = await new DesignPipeline(FrontendRunner(Normalized, parallelCalls)).CompileAsync(["counter.sv"], "counter", Path.Combine(root, "par"), "surelog-test", "normalize-test", frontend: FrontendMode.Parallel, vfe: "vfe-test");
            Assert.That(File.Exists(both), Is.True);
            Assert.That(parallelCalls, Does.Contain("surelog-test").And.Contain("vfe-test"));
            var narrowed = Normalized.Replace("\"count\",\"width\":8", "\"count\",\"width\":4");
            var ex = Assert.ThrowsAsync<InvalidOperationException>(async () => await new DesignPipeline(FrontendRunner(narrowed)).CompileAsync(["counter.sv"], "counter", Path.Combine(root, "div"), "surelog-test", "normalize-test", frontend: FrontendMode.Parallel, vfe: "vfe-test"));
            Assert.That(ex!.Message, Does.Contain("divergence"));
        }
        finally { if (Directory.Exists(root)) Directory.Delete(root, true); }
    }
    [Test] public async Task ParallelModeReportsDetailedDiagnosticsForFailuresAndDivergence()
    {
        var root = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
        try
        {
            Task<string> Fail(FakeRunner r, string name) => Task.FromResult(Assert.ThrowsAsync<InvalidOperationException>(async () => await new DesignPipeline(r).CompileAsync(["counter.sv"], "counter", Path.Combine(root, name), "surelog-test", "normalize-test", frontend: FrontendMode.Parallel, vfe: "vfe-test"))!.Message);
            var narrowed = Normalized.Replace("\"count\",\"width\":8", "\"count\",\"width\":4");
            var div = await Fail(FrontendRunner(narrowed), "div");
            Assert.That(div, Does.Contain("divergence").And.Contain("normalized.json").And.Contain("normalized.vfe.json").And.Contain("line").And.Contain("offset").And.Contain("Surelog:").And.Contain("\"width\":8").And.Contain("VFE:").And.Contain("\"width\":4"));
            FakeRunner Elab(bool surelogFails, bool vfeFails) => new((exe, args, cwd) =>
            {
                if (exe == "surelog-test") { if (surelogFails) return new(2, "", "surelog boom"); File.WriteAllText(Path.Combine(cwd, "surelog.uhdm"), "binary"); }
                else if (exe == "vfe-test") { if (vfeFails) return new(3, "", "vfe boom"); File.WriteAllText(args[args.ToList().IndexOf("--uhdm") + 1], "binary"); }
                else File.WriteAllText(args[1], Normalized);
                return new(0, "", "");
            });
            var vfeOnly = await Fail(Elab(false, true), "e1");
            Assert.That(vfeOnly, Does.Contain("VFE elaboration failed while Surelog succeeded").And.Contain("vfe boom"));
            var surelogOnly = await Fail(Elab(true, false), "e2");
            Assert.That(surelogOnly, Does.Contain("Surelog elaboration failed while VFE succeeded").And.Contain("surelog boom"));
            var both = await Fail(Elab(true, true), "e3");
            Assert.That(both, Does.Contain("both frontends failed elaboration").And.Contain("surelog boom").And.Contain("vfe boom"));
            var norm = await Fail(new((exe, args, cwd) =>
            {
                if (exe == "surelog-test") File.WriteAllText(Path.Combine(cwd, "surelog.uhdm"), "binary");
                else if (exe == "vfe-test") File.WriteAllText(args[args.ToList().IndexOf("--uhdm") + 1], "binary");
                else if (args[0].EndsWith("vfe.uhdm", StringComparison.Ordinal)) return new(7, "", "bad uhdm");
                else File.WriteAllText(args[1], Normalized);
                return new(0, "", "");
            }), "n1");
            Assert.That(norm, Does.Contain("VFE UHDM normalizer failed").And.Contain("exit 7").And.Contain("vfe.uhdm").And.Contain("bad uhdm"));
        }
        finally { if (Directory.Exists(root)) Directory.Delete(root, true); }
    }
    [Test] public async Task CompileCliSelectsFrontendAndRejectsUnknownFrontend()
    {
        var dir = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
        try
        {
            var output = new StringWriter(); var error = new StringWriter();
            Assert.That(await ToolCli.RunAsync(["compile", "counter.sv", "--top", "counter", "--output-dir", dir, "--surelog", "surelog-test", "--normalizer", "normalize-test", "--frontend", "parallel", "--vfe", "vfe-test"], output, error, FrontendRunner(Normalized)), Is.Zero, error.ToString());
            Assert.That(File.Exists(output.ToString().Trim()), Is.True);
            Assert.That(await ToolCli.RunAsync(["compile", "counter.sv", "--top", "counter", "--output-dir", dir + "x", "--frontend", "bogus"], output, error), Is.EqualTo(1));
        }
        finally { if (Directory.Exists(dir)) Directory.Delete(dir, true); if (Directory.Exists(dir + "x")) Directory.Delete(dir + "x", true); }
    }
    [Test] public void TraceParsingNormalizesFourStateAndReportsMissingOrDifferingSamples()
    {
        var expected = TraceComparison.Parse("0 0X\n1 1Z\n", 2);
        Assert.That(expected[0].Bits, Is.EqualTo("0x"));
        Assert.That(TraceComparison.Compare(expected, TraceComparison.Parse("0 0x\n1 10", 2))!.Index, Is.EqualTo(1));
        Assert.That(TraceComparison.Compare(expected, expected.Take(1).ToArray())!.Actual, Is.Null);
        Assert.Throws<FormatException>(() => TraceComparison.Parse("0 00\n0 01", 2));
        Assert.Throws<FormatException>(() => TraceComparison.Parse("0 0q", 2));
    }
    [Test] public void RegressionMatrixRunsFreshNativeEnginesAndDetectsWrongExpectedResult()
    {
        var design = NormalizedUhdm.Lower(Normalized);
        var expected = TraceComparison.Parse("0 00000000\n1 00000001\n2 00000010", 8);
        var test = new RegressionCase("counter", design, "clk", "count", 3, expected, "rst_n");
        var results = RegressionRunner.Run(test, [1, 4]);
        Assert.That(results.All(r => r.Mismatch is null), Is.True);
        var wrong = test with { Expected = TraceComparison.Parse("0 00000001\n1 00000001\n2 00000010", 8) };
        Assert.That(RegressionRunner.Run(wrong, [1])[0].Mismatch!.Index, Is.Zero);
    }
    [Test] public void Review020ResetAndUnknownInitialStateRegressions()
    {
        var design = NormalizedUhdm.Lower(Normalized);
        Assert.Throws<IrValidationException>(() => new IrDesign(design.Signals.Select(s => s.Name == "rst_n" ? new IrSignal(s.Name, new(2)) : s), design.Processes));
        var file = Path.GetTempFileName();
        try
        {
            File.WriteAllText(file, design.ToJson()); var output = new StringWriter();
            Assert.That(ToolCli.Run(["simulate", file, "--cycles", "2", "--release-reset"], output, new StringWriter()), Is.Zero);
            Assert.That(output.ToString(), Does.Contain("count=(8,0,0,0)").And.Contain("count=(8,1,0,0)"));
        }
        finally { File.Delete(file); }
    }
}
