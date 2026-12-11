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
        File.WriteAllText(Path.Combine(dir, "run.stdout"), "PASS\n");
        File.WriteAllText(Path.Combine(dir, "run.stderr"), "");
        var oracle = new Contract("positive", "PASS\n", "", 0, "fixture");
        Phase P(string name) => new(name, ["fixture"], 1, 0, false, "run.stdout", "run.stderr", Files.Hash(Path.Combine(dir, "run.stdout")), Files.Hash(Path.Combine(dir, "run.stderr")));
        good = new("control", "2state", "fixture", Files.Hash(Path.Combine(dir, "input.sv")), "compiler", "cxx", "tool", "2state", 0, "top", "1ns/1ps", [], [],
            [P("generate"), P("compile"), P("link"), P("execute")], "control/model", Files.Hash(Path.Combine(dir, "model")), oracle,
            new(0, false, true, true, "PASS\n", ""), "unavailable", "confirmed-pass", "fixture", []);
        manifest = Path.Combine(root, "manifest.json"); records = Path.Combine(root, "results.jsonl");
        File.WriteAllText(manifest, JsonSerializer.Serialize(new[] { new Probe("control", "control.sv", "2state", oracle, "", DriverHash: Files.Hash(Path.Combine(dir, "driver.cpp"))) }));
        good = good with { DriverHash = Files.Hash(Path.Combine(dir, "driver.cpp")), ManifestHash = Files.Hash(manifest), GeneratedHashes = [] };
        File.WriteAllText(Path.Combine(root, "inventory.json"), JsonSerializer.Serialize(new Inventory("compiler", "cxx", "tool", good.ManifestHash)));
        Save(good);
    }
    private void Save(Attempt a) => File.WriteAllText(records, JsonSerializer.Serialize(a) + "\n");
    [Test] public void GoodEvidenceProducesSummary() => Assert.That(Evidence.Check(manifest, records, root), Is.Zero);
    [TestCase("input.sv")][TestCase("model")][TestCase("run.stdout")][TestCase("run.stderr")][TestCase("driver.cpp")]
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
        File.WriteAllText(Path.Combine(root, "inventory.json"), JsonSerializer.Serialize(new Inventory("compiler", "cxx", "tool", hash)));
        Save(good with { Expected = oracle, ManifestHash = hash });
        Assert.Throws<InvalidDataException>(() => Evidence.Check(manifest, records, root));
    }
    [Test] public void InputAndSelfReportedHashCannotOverrideManifestSource()
    {
        var path = Path.Combine(root, "control", "input.sv");
        File.WriteAllText(path, "DIFFERENT SOURCE"); Save(good with { InputHash = Files.Hash(path) });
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
