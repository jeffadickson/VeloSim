using System.Text.Json;
using System.Text.RegularExpressions;

namespace Qualification;

// Source coordinates are part of the oracle. Blanking a line preserves them.
// Authors mark removable spans and link related decimal parameters by name.
internal sealed class ShrinkPlan
{
    private static readonly Regex Block = new(@"^\s*// vsim:(begin|end) ([A-Za-z_]\w*)\s*$");
    private static readonly Regex Number = new(@"/\*vsim:([A-Za-z_]\w*):([0-9]+)\*/([0-9]+)(?![\w.'])");
    private readonly string[] lines;
    private readonly string?[] owners;
    private readonly Dictionary<string, (int Floor, int Initial)> bounds = new();
    private readonly HashSet<string> groups = new();

    internal ShrinkPlan(string text, int stop)
    {
        lines = text.Split('\n');
        owners = new string?[lines.Length];
        if (stop < 1 || stop > lines.Length || !lines[stop-1].Contains("$stop", StringComparison.Ordinal))
            throw new ArgumentException("Select the original $stop line");
        string? active = null;
        for (int i = 0; i < lines.Length; i++)
        {
            var marker = Block.Match(lines[i]);
            if (marker.Success)
            {
                string name = marker.Groups[2].Value;
                bool begin = marker.Groups[1].Value == "begin";
                if (begin ? active != null : active != name)
                    throw new ArgumentException($"Unbalanced region on line {i+1}");
                groups.Add(name);
                owners[i] = name;
                active = begin ? name : null;
                continue;
            }
            owners[i] = active;
            if (i + 1 == stop && active != null)
                throw new ArgumentException("Keep the stop outside removable regions");
            if (Number.Replace(lines[i], "").Contains("vsim:", StringComparison.Ordinal))
                throw new ArgumentException($"Malformed marker on line {i+1}");
            foreach (Match m in Number.Matches(lines[i]))
            {
                string name = m.Groups[1].Value;
                if (!int.TryParse(m.Groups[2].Value, out int floor) ||
                    !int.TryParse(m.Groups[3].Value, out int value) || floor > value ||
                    (bounds.TryGetValue(name, out var prior) && prior != (floor, value)))
                    throw new ArgumentException($"Conflicting bounds on line {i+1}");
                bounds[name] = (floor, value);
            }
        }
        if (active != null || groups.Count + bounds.Count == 0)
            throw new ArgumentException("Expected balanced reduction markers");
    }

    // Try large deletions first, then smaller partitions. Shuffle once to
    // explore alternative local minima with a different replay seed.
    internal async Task<(string Source, int Tried, bool Exhausted)> Reduce(
        int seed, int budget, Func<string, Task<bool>> keeps)
    {
        var values = bounds.ToDictionary(p => p.Key, p => p.Value.Initial);
        var removed = new HashSet<string>();
        var order = groups.Order(StringComparer.Ordinal).ToArray();
        new Random(seed).Shuffle(order);
        string Render() => string.Join('\n', lines.Select((line, i) =>
            owners[i] is string key && removed.Contains(key) ? "" :
            Number.Replace(line, m => m.Value[..(m.Groups[3].Index - m.Index)] +
                values[m.Groups[1].Value].ToString(System.Globalization.CultureInfo.InvariantCulture))));
        string best = string.Join('\n', lines);
        static string Digest(string s) => Convert.ToHexString(
            System.Security.Cryptography.SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(s)));
        var seen = new HashSet<string> { Digest(best) };
        int revision = 0;
        var searchedAt = new Dictionary<string, int>();
        int tried = 0;
        async Task<bool> Attempt()
        {
            var next = Render();
            if (!seen.Add(Digest(next))) return false;
            tried++;
            if (!await keeps(next)) return false;
            revision++;
            best = next;
            return true;
        }
        bool changed;
        do
        {
            changed = false;
            var live = order.Where(n => !removed.Contains(n)).ToArray();
            for (int size = live.Length; size > 0; size = size == 1 ? 0 : (size + 1) / 2)
            {
                foreach (var part in live.Chunk(size))
                {
                    if (tried >= budget) return (best, tried, true);
                    var delta = part.Where(removed.Add).ToArray();
                    if (delta.Length == 0) continue;
                    if (await Attempt()) changed = true;
                    else removed.ExceptWith(delta);
                }
            }
            foreach (var (key, bound) in bounds)
            {
                // Bisection is a heuristic only. A failing predicate need
                // not be monotonic, so replay every accepted candidate.
                // Only changes to other knobs can justify re-searching
                // the same scalar after bisection reached its boundary.
                if (searchedAt.TryGetValue(key, out int last) && last == revision) continue;
                int low = bound.Floor;
                while (low < values[key])
                {
                    if (tried >= budget) return (best, tried, true);
                    int old = values[key];
                    int candidate = low == bound.Floor ? low : low + (old - low) / 2;
                    values[key] = candidate;
                    if (await Attempt()) changed = true;
                    else { values[key] = old; low = candidate + 1; }
                }
                searchedAt[key] = revision;
            }
        } while (changed);
        return (best, tried, false);
    }
}

// Offline, dual-build oracle. Only an exact stop in the requested model
// together with a clean witness in the control can preserve a counterexample.
internal static partial class Shrink
{
    internal static async Task<int> Run(string[] args)
    {
        string input = Path.GetFullPath(args[1]), root = Path.GetFullPath(args[2]);
        string bad = Path.GetFullPath(args[3]), good = Path.GetFullPath(args[4]);
        string mode = args[5], witness = args[7];
        if (mode is not ("2state" or "4state") || string.IsNullOrWhiteSpace(witness) ||
            witness.IndexOfAny(['\r','\n']) >= 0 || !int.TryParse(args[6], out int stop) ||
            !int.TryParse(args[8], out int budget) || budget is < 1 or > 10000 ||
            !int.TryParse(args[9], out int seed)) throw new ArgumentException("Invalid shrink options");
        string source = File.ReadAllText(input);
        var plan = new ShrinkPlan(source, stop);
        string badHash = Files.Hash(bad), goodHash = Files.Hash(good);
        if (badHash == goodHash) throw new ArgumentException("Expected distinct compiler builds");
        Files.NewRoot(root);
        var metadata = new { command = "qualification.shrink", mode, stop, witness, seed, budget,
            inputHash = Files.Hash(input), badHash, goodHash, runtime = Environment.Version.ToString() };
        File.WriteAllText(Path.Combine(root, "request.json"), JsonSerializer.Serialize(metadata));
        int serial = 0;
        async Task<bool> Observe(string text, string stage)
        {
            string id = (++serial).ToString("D5", System.Globalization.CultureInfo.InvariantCulture);
            var folder = Path.Combine(root, id);
            Files.NewRoot(folder);
            foreach (bool control in new[] { false, true })
            {
                string cwd = Path.Combine(folder, control ? "control" : "target");
                Files.NewRoot(cwd);
                var file = Path.Combine(cwd, "case.sv");
                await File.WriteAllTextAsync(file, text);
                var options = new List<string> { "--binary", "-O0", "--verilator-compat", "--top", "t",
                    "--timescale", "1ns/1ns", "--Mdir", "model" };
                if (mode == "4state") options.Add("--4state");
                options.Add("case.sv");
                var build = await Processes.Run("build", control ? good : bad, options, cwd, 1200);
                Phase? sim = null;
                string exe = Path.Combine(cwd, "model", OperatingSystem.IsWindows() ? "Vt.exe" : "Vt");
                if (!build.Timeout && build.ExitCode == 0 && File.Exists(exe))
                    sim = await Processes.Run("simulate", exe, [], cwd, 120);
                bool matched = sim != null && Match(control, sim.ExitCode, sim.Timeout,
                    File.ReadAllText(Path.Combine(cwd, sim.Stdout)),
                    File.ReadAllText(Path.Combine(cwd, sim.Stderr)), stop, witness);
                File.AppendAllText(Path.Combine(root, "attempts.jsonl"), JsonSerializer.Serialize(new {
                    id, stage, control, sourceHash = Files.Hash(file), build, sim, matched,
                    artifact = sim == null ? null : Files.Hash(exe) }) + "\n");
                if (!matched) return false;
            }
            return true;
        }
        if (!await Observe(source, "baseline") || !await Observe(source, "baseline-repeat"))
            throw new InvalidOperationException("Original failure did not reproduce twice");
        var result = await plan.Reduce(seed, budget, text => Observe(text, "candidate"));
        if (!await Observe(result.Source, "final") || !await Observe(result.Source, "final-repeat"))
            throw new InvalidOperationException("Final replay did not reproduce twice");
        if (Files.Hash(bad) != badHash || Files.Hash(good) != goodHash ||
            Files.Hash(input) != metadata.inputHash) throw new InvalidOperationException("Changed inputs");
        var temp = Path.Combine(root, "result.tmp");
        await File.WriteAllTextAsync(temp, result.Source);
        var summary = JsonSerializer.Serialize(new { metadata, result.Tried, result.Exhausted,
            originalBytes = new FileInfo(input).Length, reducedBytes = new FileInfo(temp).Length,
            resultHash = Files.Hash(temp), observations = serial, qualified = false });
        await File.WriteAllTextAsync(Path.Combine(root, "summary.json"), summary);
        File.Move(temp, Path.Combine(root, "reduced.sv"));
        Console.WriteLine(summary);
        return 0;
    }
}
