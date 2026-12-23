using Hedgehog.Linq;
using NUnit.Framework;
using Qualification;

namespace Reduction;

[TestFixture]
internal sealed class ShrinkTests
{
    // Discontiguous spans sharing a name represent one logical transaction.
    private const string Example = "// vsim:begin trace\nint log;\n// vsim:end trace\n" +
        "// vsim:begin need\nint data;\n// vsim:end need\n" +
        "// vsim:begin trace\nlog=7;\n// vsim:end trace\n$stop;";

    [Test]
    public async Task KeepOnlyRequiredTransaction()
    {
        var plan = new ShrinkPlan(Example, 10);
        var seen = new List<string>();
        var result = await plan.Reduce(2238, 8, s =>
        {
            Assert.That(s.Contains("int log;"), Is.EqualTo(s.Contains("log=7;")));
            seen.Add(s);
            return Task.FromResult(s.Contains("int data;"));
        });
        Assert.That(result.Source, Is.EqualTo("\n\n\n// vsim:begin need\nint data;\n// vsim:end need\n\n\n\n$stop;"));
        Assert.That(result.Tried, Is.EqualTo(seen.Distinct().Count()));
        Assert.That(result.Exhausted, Is.False);
    }

    [Test]
    public async Task PreserveLastAcceptedOnBudget()
    {
        var result = await new ShrinkPlan(Example, 10).Reduce(7, 1, _ => Task.FromResult(false));
        Assert.That(result, Is.EqualTo((Example, 1, true)));
    }

    // An independent threshold predicate stands in for a failure that only
    // occurs above a particular vector width. Both annotations must agree.
    private static bool Threshold(int bound)
    {
        string Render(int n) => $"bit [/*vsim:w:1*/{n}:0] a;\nrepeat (/*vsim:w:1*/{n}) drive;\n$stop;";
        var plan = new ShrinkPlan(Render(1024), 3);
        var result = plan.Reduce(2238, 64, s =>
        {
            var n = int.Parse(s.Split("*/")[1].Split(':')[0]);
            return Task.FromResult(n >= bound && s == Render(n));
        }).GetAwaiter().GetResult();
        return result.Source == Render(bound) && !result.Exhausted && result.Tried <= 12;
    }

    [Test]
    public void AvoidRepeatedBisection()
    {
        // The old search retried 6 and 8 after finding the 10-bit limit.
        for (int n = 1; n <= 1024; ++n)
            Assert.That(Threshold(n), Is.True, $"threshold {n}");
    }

    [Test]
    public void CsCheckWidths() =>
        CsCheck.Check.Sample(CsCheck.Gen.Int[1, 1024], Threshold, seed: "0N0XIzNsQ0O2", iter: 512, threads: 1);

    [Test]
    public void HedgehogWidths() =>
        Gen.Int32(Hedgehog.Linq.Range.LinearInt32(1, 1024)).Select(Threshold).ForAll().Check();

    [TestCase("nothing")]
    [TestCase("// vsim:begin x")]
    [TestCase("// vsim:end x")]
    [TestCase("// vsim:begin x\n// vsim:end y")]
    [TestCase("// vsim:begin x\n// vsim:begin x\n// vsim:end x")]
    [TestCase("/*vsim:w:4*/3")]
    [TestCase("/*vsim:w:1*/3 /*vsim:w:1*/4")]
    [TestCase("/*vsim:w:1*/999999999999")]
    [TestCase("/*vsim:w:0*/8'h7")]
    public void RejectMalformed(string fragment) =>
        Assert.Throws<ArgumentException>(() => new ShrinkPlan("$stop;\n" + fragment, 1));

    [Test]
    public void ProtectStop()
    {
        Assert.Throws<ArgumentException>(() => new ShrinkPlan(Example, 0));
        Assert.Throws<ArgumentException>(() => new ShrinkPlan(Example, 11));
        Assert.Throws<ArgumentException>(() => new ShrinkPlan(Example, 2));
        Assert.Throws<ArgumentException>(() => new ShrinkPlan("// vsim:begin g\n$stop;\n// vsim:end g", 2));
    }

    [Test]
    public void ExactStopAndControl()
    {
        const string stop = "%Error: case.sv:7: Verilog $stop";
        bool Match(string stdout, int exit = 1, bool control = false, bool timeout = false, string err = "")
            => Shrink.Match(control, exit, timeout, stdout, err, 7, "END");
        Assert.That(Match("trace\r\n" + stop + "\r\n"), Is.True);
        Assert.That(Match("trace\nEND\n", 0, true), Is.True);
        Assert.That(Match(stop, 0), Is.False);
        Assert.That(Match(stop, timeout:true), Is.False);
        Assert.That(Match(stop, err:"warning"), Is.False);
        Assert.That(Match(stop.Replace(":7:", ":8:")), Is.False);
        Assert.That(Match("END\n" + stop), Is.False);
        Assert.That(Match(stop + "\n" + stop), Is.False);
        Assert.That(Match(stop + "\nEND", 0, true), Is.False);
        Assert.That(Match("END", 1, true), Is.False);
        Assert.That(Match("END\nmore", 0, true), Is.False);
    }
}
