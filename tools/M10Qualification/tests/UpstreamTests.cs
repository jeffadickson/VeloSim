using NUnit.Framework;
using Qualification;

namespace QualificationTests;

public class UpstreamTests
{
    [Test]
    public void HistoricalMentionsPreserveExplicitSuffixesAndDeduplicate()
    {
        Assert.That(Upstream.Mentions("t_alpha{,_two,_three} t_alpha t_beta. not_a_test_name"),
            Is.EqualTo(new[] { "t_alpha", "t_alpha_three", "t_alpha_two", "t_beta" }));
    }

    [Test]
    public void AdditionalContractsCannotUsePlainHost()
    {
        string[] plain = ["# driver", "", "import vltest_bootstrap", "test.scenarios('simulator')",
                          "test.compile()", "test.execute()", "test.passes()"];
        Assert.That(Upstream.Plain(plain), Is.True);
        Assert.That(Upstream.Plain(plain.Append("test.file_grep(test.stats, 'x')")), Is.False);
        Assert.That(Upstream.Plain(plain.Where(line => line != "test.execute()")), Is.False);
        plain[4] = "test.compile(fails=True)";
        Assert.That(Upstream.Plain(plain), Is.False);
    }

    [TestCase(0)]
    [TestCase(9)]
    public void InvalidConcurrencyRejectedBeforeReadingAnyInputs(int jobs)
    {
        Assert.ThrowsAsync<ArgumentOutOfRangeException>(() =>
            Upstream.Screen("", "", "", "", "", "", "", jobs));
    }

    [Test]
    public async Task InventoryExcludesAmbiguousInputsWithoutLaunchingCompiler()
    {
        var root = Directory.CreateTempSubdirectory("upstream-test-").FullName;
        var one = Path.Combine(root, "a");
        var two = Path.Combine(root, "b");
        var plan = Path.Combine(root, "plan.md");
        File.WriteAllText(plan, "t_custom t_changed t_missing t_include");
        foreach (var tree in new[] { one, two })
        {
            var dir = Directory.CreateDirectory(Path.Combine(tree, "test_regress", "t")).FullName;
            foreach (var id in new[] { "t_custom", "t_changed", "t_include" })
            {
                File.WriteAllText(Path.Combine(dir, id + ".py"), id == "t_custom" ? "test.lint()" :
                    "import vltest_bootstrap\ntest.scenarios('simulator')\ntest.compile()\ntest.execute()\ntest.passes()");
                File.WriteAllText(Path.Combine(dir, id + ".v"), id == "t_changed" ? tree : "module t; `include \"x\"");
            }
        }
        var output = Path.Combine(root, "out");
        Assert.That(await Upstream.Screen(one, two, plan, plan, plan, plan, output, 2), Is.Zero);
        var lines = File.ReadAllLines(Path.Combine(output, "screen.jsonl"));
        Assert.That(lines.Length, Is.EqualTo(4));
        foreach (var outcome in new[] { "custom-driver", "version-difference", "missing-pair", "requires-adapter" })
            Assert.That(lines.Count(line => line.Contains(outcome, StringComparison.Ordinal)), Is.EqualTo(1));
        Assert.That(lines.All(line => line.Contains("\"qualified\":false", StringComparison.Ordinal)), Is.True);
        Assert.ThrowsAsync<InvalidDataException>(() => Upstream.Screen(one, two, plan, plan, plan, plan, output, 2));
    }
}
