using System.Text.Json;
using NUnit.Framework;
using Qualification;

namespace QualificationTests;

public class EvidenceTests
{
    private string root = "";
    private string manifest = "";
    private string records = "";
    private Attempt good = null!;

    [SetUp] public void Setup()
    {
        root = Path.Combine(TestContext.CurrentContext.WorkDirectory, "fixture-" + Guid.NewGuid().ToString("N"));
        Files.NewRoot(root);
        var dir = Path.Combine(root, "control"); Directory.CreateDirectory(dir);
        File.WriteAllText(Path.Combine(dir, "input.sv"), "module top; endmodule");
        File.WriteAllText(Path.Combine(root, "control.sv"), "module top; endmodule");
        File.WriteAllText(Path.Combine(dir, "model"), "fresh fixture artifact");
        File.WriteAllText(Path.Combine(dir, "driver.cpp"), "fixture driver");
        var compiler = Path.Combine(root, "compiler"); var cxx = Path.Combine(root, "cxx");
        File.WriteAllText(compiler, "fixture compiler"); File.WriteAllText(cxx, "fixture cxx");
        Directory.CreateDirectory(Path.Combine(dir, "gen"));
        File.WriteAllText(Path.Combine(dir, "gen", "Vtop.h"), "fixture generated header");
        foreach (var phase in new[] { "generate", "compile", "link", "execute" })
        {
            File.WriteAllText(Path.Combine(dir, phase + ".stdout"), phase == "execute" ? "PASS\n" : "");
            File.WriteAllText(Path.Combine(dir, phase + ".stderr"), "");
        }
        var oracle = new Contract("positive", "PASS\n", "", 0, "fixture");
        Phase P(string name) => new(name, name switch {
            "generate" => [compiler, "--cc", "--top", "top", "--threads", "1", "--Mdir", "gen", "input.sv"],
            "compile" => [cxx, "-std=c++20", "-O3", "-fvectorize", "-fslp-vectorize", "-pthread", "-Igen", "-c", "driver.cpp", "-o", "model.o"],
            "link" => [cxx, "-pthread", "model.o", "-o", "model"],
            _ => [Path.Combine(dir, "model")]
        }, 1, 0, false, name + ".stdout", name + ".stderr", Files.Hash(Path.Combine(dir, name + ".stdout")), Files.Hash(Path.Combine(dir, name + ".stderr")));
        good = new("control", "2state", "fixture", Files.Hash(Path.Combine(dir, "input.sv")), Files.Hash(compiler), Files.Hash(cxx), "tool", "2state", 0, "top", "1ns/1ps", [], [],
            [P("generate"), P("compile"), P("link"), P("execute")], "control/model", Files.Hash(Path.Combine(dir, "model")), oracle,
            new(0, false, true, true, "PASS\n", ""), "unavailable", "confirmed-pass", "fixture", []);
        manifest = Path.Combine(root, "manifest.json"); records = Path.Combine(root, "results.jsonl");
        File.WriteAllText(manifest, JsonSerializer.Serialize(new[] { new Probe("control", "control.sv", "2state", oracle, "", DriverHash: Files.Hash(Path.Combine(dir, "driver.cpp"))) }));
        good = good with { DriverHash = Files.Hash(Path.Combine(dir, "driver.cpp")), ManifestHash = Files.Hash(manifest), GeneratedHashes = new() { ["gen/Vtop.h"] = Files.Hash(Path.Combine(dir, "gen", "Vtop.h")) } };
        File.WriteAllText(Path.Combine(root, "inventory.json"), JsonSerializer.Serialize(new Inventory(good.CompilerHash, good.CxxHash, "tool", good.ManifestHash)));
        Save(good);
    }
    private void Save(Attempt a) => File.WriteAllText(records, JsonSerializer.Serialize(a) + "\n");
    [Test]
    public void DifferentFileCannotStandInForExecutedModel()
    {
        Save(good with { Artifact = "control/input.sv", ArtifactHash = good.InputHash });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void GoodEvidenceProducesSummary() => Assert.That(Evidence.Check(manifest, records, root), Is.Zero);
    [TestCase("PASS\n", false, "confirmed-pass")]
    [TestCase("PASS\nextra\n", false, "reference-disagreement")]
    [TestCase("PASS\n", true, "reference-unavailable")]
    public void RequiredReferenceCannotSilentlyDisagree(string transcript, bool timeout, string expected)
    {
        var dir = Path.Combine(root, "control");
        var probe = new Probe("control", "control.sv", "2state", good.Expected, "", ReferenceStdout: "PASS\n");
        Assert.That(Evidence.CheckedVerdict(probe, good.Observed, dir, null), Is.EqualTo("reference-unavailable"));
        Phase Log(string name, string[] command, string stdout)
        {
            var output = Path.Combine(dir, name + ".stdout");
            var error = Path.Combine(dir, name + ".stderr");
            File.WriteAllText(output, stdout);
            File.WriteAllText(error, "");
            return new(name, command, 1, 0, false, name + ".stdout", name + ".stderr", Files.Hash(output), Files.Hash(error));
        }
        var compile = Log("reference-compile", ["/usr/bin/iverilog", "-g2012", "-s", "top", "-o", "reference.vvp", "input.sv"], "");
        var run = Log("reference-run", ["/usr/bin/vvp", "-N", "reference.vvp"], transcript) with { Timeout = timeout };
        var path = Path.Combine(dir, "reference.json");
        File.WriteAllText(path, JsonSerializer.Serialize(new ReferenceEvidence(compile, run)));
        var hash = Files.Hash(path);
        Assert.That(Evidence.CheckedVerdict(probe, good.Observed, dir, hash), Is.EqualTo(expected));
        File.AppendAllText(Path.Combine(dir, run.Stdout), "extra");
        Assert.Throws<InvalidDataException>(() => Evidence.CheckedVerdict(probe, good.Observed, dir, hash));
    }
    [Test] public void RejectChangedTimeUnits()
    {
        Save(good with { Timescale = "10ns/100ps" });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test]
    public void OtherPhaseCannotSupplyExecutionLog()
    {
        Save(good with { Phases = good.Phases.Select(p => p.Name == "execute" ?
            p with { Stderr = "link.stderr" } : p).ToArray() });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }

    [TestCase("input.sv")][TestCase("model")][TestCase("execute.stdout")][TestCase("execute.stderr")][TestCase("driver.cpp")]
    public void CorruptedArtifactRejected(string file)
    {
        File.AppendAllText(Path.Combine(root, "control", file), "CORRUPTION");
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void ContradictoryObservationRejected()
    {
        Save(good with { Observed = good.Observed with { ExitCode = 1 } });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void ForgedVerdictRejected()
    {
        Save(good with { Verdict = "confirmed-other-failure" });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void ChangedContractRejected()
    {
        Save(good with { Expected = good.Expected with { Stdout = "WRONG" } });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void FailedCompileAndLaterSuccessCannotPass()
    {
        Save(good with { Phases = good.Phases.Select(p => p.Name == "compile" ? p with { ExitCode = 1 } : p).ToArray() });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void DuplicateSuccessfulGenerateCannotReplaceCompileAndLink()
    {
        Save(good with { Phases = [good.Phases[0], good.Phases[0], good.Phases[0], good.Phases[3]] });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void NegativeCannotInflatePositiveCount()
    {
        var oracle = good.Expected with { Kind = "negative" };
        File.WriteAllText(manifest, JsonSerializer.Serialize(new[] { new Probe("control", "control.sv", "2state", oracle, "", DriverHash: good.DriverHash) }));
        var hash = Files.Hash(manifest);
        File.WriteAllText(Path.Combine(root, "inventory.json"), JsonSerializer.Serialize(new Inventory(good.CompilerHash, good.CxxHash, "tool", hash)));
        Save(good with { Expected = oracle, ManifestHash = hash });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void InputAndSelfReportedHashCannotOverrideManifestSource()
    {
        var path = Path.Combine(root, "control", "input.sv");
        File.WriteAllText(path, "DIFFERENT SOURCE"); Save(good with { InputHash = Files.Hash(path) });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void AlteredGenerationCommandRejected()
    {
        Save(good with { Phases = good.Phases.Select(p => p.Name == "generate" ? p with { Command = ["wrong-compiler", "--no-assert", "wrong.sv"] } : p).ToArray() });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void EmptySuccessfulGeneratedInventoryRejected()
    {
        Save(good with { GeneratedHashes = [] });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void TraversalRejected() => Assert.Throws<InvalidDataException>(() => Files.Contained(root, "../outside"));
    [Test] public void ExistingOutputCannotBeReused() => Assert.Throws<InvalidDataException>(() => Files.NewRoot(root));
    [Test] public void MissingOutputParentRejected() => Assert.Throws<DirectoryNotFoundException>(() => Files.NewRoot(Path.Combine(root, "absent", "child")));
    [Test] public void MalformedManifestRejected()
    {
        File.WriteAllText(manifest, "null");
        Assert.Throws<InvalidDataException>(() => Files.Probes(manifest));
        File.WriteAllText(manifest, "{");
        Assert.Throws<JsonException>(() => Files.Probes(manifest));
        File.WriteAllText(manifest, JsonSerializer.Serialize(new[] { new Probe("../escape", "control.sv", "2state", good.Expected, "") }));
        Assert.Throws<InvalidDataException>(() => Files.Probes(manifest));
    }
    [Test] public void ImporterDoesNotInventMissingSuite()
    {
        Assert.Throws<DirectoryNotFoundException>(() => Importer.Import(Path.Combine(root, "absent"), "e", "s", root, "out"));
        var eligible = Path.Combine(root, "eligible.txt"); var status = Path.Combine(root, "statuses.tsv");
        File.WriteAllText(eligible, "t_a\n"); File.WriteAllText(status, "t_a\tPASS\n");
        Assert.Throws<InvalidDataException>(() => Importer.Import(root, eligible, status, root, Path.Combine(root, "import")));
        File.WriteAllText(status, "t_a PASS\n");
        Assert.Throws<InvalidDataException>(() => Importer.Import(root, eligible, status, root, Path.Combine(root, "import")));
    }
    [Test] public void ImporterSnapshotsStableSynthetic1112IdFixture()
    {
        // This is a synthetic importer fixture, never a substitute regression suite.
        var suite = Path.Combine(root, "synthetic-suite"); var scripts = Path.Combine(root, "scripts");
        Directory.CreateDirectory(suite); Directory.CreateDirectory(scripts);
        var tests = Path.Combine(suite, "test_regress", "t"); Directory.CreateDirectory(tests);
        var ids = Enumerable.Range(0, 1112).Select(i => $"t_fixture{i:D4}").ToArray();
        foreach (var id in ids) File.WriteAllText(Path.Combine(tests, id + ".pl"), "synthetic oracle fixture\n");
        foreach (var name in new[] { "run-all.ps1", "run-one.ps1", "classify.ps1" }) File.WriteAllText(Path.Combine(scripts, name), "# synthetic; never executed\n");
        var eligible = Path.Combine(root, "eligible.txt"); var statuses = Path.Combine(root, "statuses.tsv");
        File.WriteAllLines(eligible, ids); File.WriteAllLines(statuses, ids.Select(id => id + "\tNOT_RUN"));
        var original = Files.Hash(eligible);
        var output = Path.Combine(root, "imported");
        Assert.That(Importer.Import(suite, eligible, statuses, scripts, output), Is.Zero);
        using var inventory = JsonDocument.Parse(File.ReadAllText(Path.Combine(output, "inventory.json")));
        Assert.That(inventory.RootElement.GetProperty("denominator").GetInt32(), Is.EqualTo(1112));
        Assert.That(inventory.RootElement.GetProperty("records").GetArrayLength(), Is.EqualTo(1117));
        Assert.That(Files.Hash(eligible), Is.EqualTo(original));
        foreach (var record in inventory.RootElement.GetProperty("records").EnumerateArray())
            Assert.That(Files.Hash(Path.Combine(output, record.GetProperty("snapshot").GetString()!)), Is.EqualTo(record.GetProperty("sha256").GetString()));
    }
    [Test] public async Task DeadlineRejectsLongRunningChild()
    {
        var phase = OperatingSystem.IsWindows()
            ? await Processes.Run("deadline", "ping.exe", ["-n", "20", "127.0.0.1"], root, 1)
            : await Processes.Run("deadline", "/bin/sleep", ["20"], root, 1);
        Assert.That(phase.Timeout, Is.True);
        Assert.That(phase.DurationMs, Is.LessThan(10000));
    }

    [Test] public async Task EndlessOutputIsStoppedAtTheLimit()
    {
        var phase = OperatingSystem.IsWindows()
            ? await Processes.Run("endless", "cmd.exe", ["/c", "for /l %i in (0,0,1) do @echo y"], root, 60, maxCharactersPerStream: 100_000)
            : await Processes.Run("endless", "/bin/sh", ["-c", "while :; do echo y; done"], root, 60, maxCharactersPerStream: 100_000);
        Assert.That(phase.Timeout, Is.True);
        Assert.That(phase.DurationMs, Is.LessThan(30000));
        Assert.That(File.ReadAllText(Path.Combine(root, phase.Stdout)), Is.EqualTo("OUTPUT_LIMIT_EXCEEDED\n"));
        Assert.That(File.ReadAllText(Path.Combine(root, phase.Stderr)), Is.Empty);
    }

    [TestCase(10_000, false)]
    [TestCase(9_999, true)]
    public async Task OutputUpToTheLimitIsKeptWhole(int limit, bool stopped)
    {
        if (OperatingSystem.IsWindows()) Assert.Ignore("Needs /bin/sh.");
        var phase = await Processes.Run("limit", "/bin/sh", ["-c", "head -c 10000 /dev/zero | tr '\\0' y"], root, 30, maxCharactersPerStream: limit);
        Assert.That(phase.Timeout, Is.EqualTo(stopped));
        Assert.That(File.ReadAllText(Path.Combine(root, phase.Stdout)), Is.EqualTo(stopped ? "OUTPUT_LIMIT_EXCEEDED\n" : new string('y', 10_000)));
    }

    [Test] public async Task ProcessStreamsAndExitCaptured()
    {
        // The test host is an independently launched audit-owned .NET child.
        var exe = Environment.GetEnvironmentVariable("DOTNET_HOST_PATH") ?? "dotnet";
        var p = await Processes.Run("version", exe, ["--version"], root, 10);
        Assert.That(p.ExitCode, Is.Zero); Assert.That(p.Timeout, Is.False);
        Assert.That(File.ReadAllText(Path.Combine(root, p.Stdout)), Is.Not.Empty);
        Assert.That(p.StdoutHash, Is.EqualTo(Files.Hash(Path.Combine(root, p.Stdout))));
    }
}
