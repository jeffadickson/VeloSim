using NUnit.Framework;
using Qualification;

namespace QualificationTests;

public class CheckerTests
{
    private static readonly Contract Positive = new("positive", "PASS\n", "", 0, "");
    private static Observation Good() => new(0, false, true, true, "PASS\n", "");

    [Test] public void PositiveControl() => Assert.That(Checker.Accept(Positive, Good()), Is.True);
    [TestCase(1)]
    [TestCase(137)]
    [TestCase(139)]
    public void MatchingFailureCannotBePositive(int exit) =>
        Assert.That(Checker.Accept(Positive with { ExitCode = exit }, Good() with { ExitCode = exit }), Is.False);
    [TestCase("%Error: failure\nPASS\n")]
    [TestCase("PASS\n%Error: failure\n")]
    [TestCase("PASS\nPASS\n")]
    [TestCase("")]
    [TestCase("WRONG\n")]
    public void ExactOutputRequired(string stdout) => Assert.That(Checker.Accept(Positive, Good() with { Stdout = stdout }), Is.False);

    [Test] public void MarkerBeforeCrash() => Assert.That(Checker.Accept(Positive, Good() with { ExitCode = 139 }), Is.False);
    [Test] public void StderrOnlyFailure() => Assert.That(Checker.Accept(Positive, Good() with { Stderr = "failure" }), Is.False);
    [Test] public void Hang() => Assert.That(Checker.Accept(Positive, Good() with { Timeout = true }), Is.False);
    [Test] public void Oom() => Assert.That(Checker.Accept(Positive, Good() with { ExitCode = 137 }), Is.False);
    [Test] public void StaleBinary() => Assert.That(Checker.Accept(Positive, Good() with { FreshArtifact = false }), Is.False);
    [Test] public void FailedCompilationCannotReuse() => Assert.That(Checker.Accept(Positive, Good() with { CompileSucceeded = false }), Is.False);
    [Test] public void ExpectedDiagnosticIsSeparate()
    {
        var c = new Contract("negative", "", "expected diagnostic\n", 1, "diagnostic");
        Assert.That(Checker.Accept(c, Good() with { ExitCode = 1, Stdout = "", Stderr = "expected diagnostic\n" }), Is.True);
        Assert.That(Checker.Accept(c, Good()), Is.False);
    }
    [Test] public void DuplicateAndMissingIdsAreRejected()
    {
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds(["a", "a"], ["a"]));
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds(["a", "b"], ["a"]));
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds(["a"], ["a", "a"]));
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds(["a"], ["b"]));
        Assert.DoesNotThrow(() => Checker.ValidateIds(["a", "b"], ["b", "a"]));
    }
    [Test] public void UnknownContractKindFailsClosed() => Assert.That(Checker.Accept(Positive with { Kind = "mystery" }, Good()), Is.False);
    [Test] public void EmptyIdsRejected()
    {
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds([""], [""]));
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds(["a"], [" "]));
        Assert.Throws<InvalidDataException>(() => Checker.ValidateIds(["a"], ["a", "b"]));
        Assert.DoesNotThrow(() => Checker.ValidateIds([], []));
    }
    [Test] public void CompilerDiagnosticRequiresFailedGenerationAndNoArtifact()
    {
        var c = new Contract("compile-negative", "", "syntax error\n", 1, "syntax rejection");
        var o = new Observation(1, false, false, false, "", "syntax error\n");
        Assert.That(Checker.Accept(c, o), Is.True);
        Assert.That(Checker.Accept(c, o with { CompileSucceeded = true }), Is.False);
        Assert.That(Checker.Accept(c, o with { FreshArtifact = true }), Is.False);
        Assert.That(Checker.Accept(c, o with { ExitCode = 0 }), Is.False);
    }
    [Test] public void ReproducibleArbitraryOutputCannotBypassExactOracle()
    {
        // FsCheck supplies generated strings and shrinking; throwing retains minimized counterexamples.
        var config = FsCheck.Config.QuickThrowOnFailure.WithMaxTest(1000).WithReplay(
            Microsoft.FSharp.Core.FSharpOption<FsCheck.Replay>.Some(new FsCheck.Replay(new FsCheck.Rnd(530053UL), null)));
        FsCheck.Check.One(config, FsCheck.Fluent.Prop.ForAll<string>(s =>
            Checker.Accept(Positive, Good() with { Stdout = s ?? "" }) == (s == "PASS\n")));
    }
}
