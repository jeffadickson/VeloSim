using System.Text.Json;
using System.Text.RegularExpressions;

namespace Qualification;

/// <summary>Screen named historical examples without inferring regression eligibility.</summary>
internal static class Upstream
{
    // Expand explicit brace shorthand only. Never infer IDs from similar names.
    internal static string[] Mentions(string plan) =>
        Regex.Matches(plan, @"\bt_[a-zA-Z0-9_]+(?:\{[a-zA-Z0-9_,]+\})?")
            .SelectMany(m => m.Value.TrimEnd('}').Split('{') switch
            {
                [var name, var tails] => tails.Split(',').Select(t => name + t),
                _ => new[] { m.Value }
            }).Distinct(StringComparer.Ordinal).Order(StringComparer.Ordinal).ToArray();

    // A narrow allowlist keeps custom flags, expected errors, golden output,
    // stats checks and additional driver code out of this simple host.
    internal static bool Plain(IEnumerable<string> lines) =>
        lines.Select(l => l.Trim()).Where(l => l.Length != 0 && !l.StartsWith('#'))
             .SequenceEqual(["import vltest_bootstrap", "test.scenarios('simulator')",
                             "test.compile()", "test.execute()", "test.passes()"]);

    private sealed record Entry(string Id, string Driver, string? Source, bool PlainDriver);

    private static Dictionary<string, Entry> Inventory(string tree)
    {
        string root = Path.Combine(tree, "test_regress", "t");
        if (!Directory.Exists(root)) throw new DirectoryNotFoundException(root);
        return Directory.EnumerateFiles(root, "t_*.py").Order(StringComparer.Ordinal)
            .Select(path => new Entry(Path.GetFileNameWithoutExtension(path), Files.Hash(path),
                File.Exists(Path.ChangeExtension(path, ".v")) ? Files.Hash(Path.ChangeExtension(path, ".v")) : null,
                Plain(File.ReadLines(path)))).ToDictionary(e => e.Id, StringComparer.Ordinal);
    }

    internal static async Task<int> Screen(string first, string second, string plan, string host,
                                         string cc, string cxx, string output, int jobs)
    {
        if (jobs is < 1 or > 8) throw new ArgumentOutOfRangeException(nameof(jobs));
        var a = Inventory(first);
        var b = Inventory(second);
        var ids = Mentions(File.ReadAllText(plan));
        if (ids.Length == 0) throw new InvalidDataException("No historical IDs");
        output = Path.GetFullPath(output);
        cc = Path.GetFullPath(cc);
        cxx = Path.GetFullPath(cxx);
        var provenance = new { compiler = Files.Hash(cc), cxx = Files.Hash(cxx), host = Files.Hash(host),
            plan = Files.Hash(plan), tool = Files.Hash(typeof(Upstream).Assembly.Location), jobs,
            mode = "2state", seed = 0, eligible = 1112, qualificationCredit = 0 };
        Files.NewRoot(output);
        File.WriteAllText(Path.Combine(output, "inventory.json"), JsonSerializer.Serialize(new { provenance, a, b }));
        var results = Path.Combine(output, "screen.jsonl");
        var gate = new object();
        await Parallel.ForEachAsync(ids, new ParallelOptions { MaxDegreeOfParallelism = jobs }, async (id, _) =>
        {
            var x = a.GetValueOrDefault(id);
            var y = b.GetValueOrDefault(id);
            var phases = new List<Phase>();
            var dir = Path.Combine(output, id);
            async Task<string> Exercise()
            {
                if (x?.Source is null || y?.Source is null) return "missing-pair";
                if (x != y) return "version-difference";
                if (!y.PlainDriver) return "custom-driver";
                var source = Path.Combine(second, "test_regress", "t", id + ".v");
                var text = File.ReadAllText(source);
                if (!Regex.IsMatch(text, @"(?m)^\s*module\s+t\b") || text.Contains("`include", StringComparison.Ordinal))
                    return "requires-adapter";
                Files.NewRoot(dir);
                var input = Path.Combine(dir, "input.v");
                File.Copy(source, input);
                if (Files.Hash(input) != y.Source) throw new InvalidDataException("Source changed");
                async Task<bool> Step(string name, string executable, string[] args, int seconds)
                {
                    var phase = await Processes.Run(name, executable, args, dir, seconds);
                    phases.Add(phase);
                    return !phase.Timeout && phase.ExitCode == 0;
                }
                if (!await Step("generate", cc, ["--cc", "--threads", "1", "--top", "t", "--Mdir", "gen", "input.v"], 30))
                    return "generation-failure";
                if (!await Step("compile", cxx, ["-std=c++20", "-O3", "-fvectorize", "-fslp-vectorize",
                    "-pthread", "-Igen", "-c", Path.GetFullPath(host), "-o", "model.o"], 90)) return "compile-failure";
                if (!await Step("link", cxx, ["-pthread", "model.o", "-o", "model"], 30)) return "link-failure";
                if (!await Step("execute", Path.Combine(dir, "model"), [], 5)) return "execution-failure";
                var stdout = File.ReadAllText(Path.Combine(dir, "execute.stdout"));
                if (File.ReadAllText(Path.Combine(dir, "execute.stderr")).Length != 0 ||
                    stdout.Contains("%Error", StringComparison.Ordinal)) return "diagnostic-output";
                return stdout.Contains("*-* All Finished *-*", StringComparison.Ordinal) ? "marker-only" : "missing-marker";
            }
            string outcome = await Exercise();
            if (phases.Any(p => p.Timeout)) outcome = "timeout";
            var line = JsonSerializer.Serialize(new { id, outcome, first = x, second = y, phases, qualified = false });
            lock (gate) File.AppendAllText(results, line + "\n");
        });
        return 0;
    }
}
