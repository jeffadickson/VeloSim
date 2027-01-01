using System.Collections.Concurrent;
using System.Numerics;

namespace RandomDesigns;

/// <summary>Runs many random designs: to compare chosen models, or for a limited time as a nightly test.</summary>
public static class Runs
{
    static string Design(long seed, double size, bool four, bool plain, string with = "") => Gen.Make(seed, size, four, false, plain, with);

    static T InFolder<T>(Simulators sim, long seed, string design, string keep, Func<string, T> what, Func<T, bool> bad)
    {
        var folder = sim.NewFolder($"seed{seed}_");
        try
        {
            File.WriteAllText(Path.Combine(folder, "t.sv"), design); var r = what(folder);
            if (bad(r)) { Directory.CreateDirectory(keep); File.Copy(Path.Combine(folder, "t.sv"), Path.Combine(keep, $"s{seed}.sv"), true); }
            return r;
        }
        finally { try { Directory.Delete(folder, true); } catch (IOException) { } }
    }

    static void Threads(int jobs, Action work) { var all = Enumerable.Range(0, jobs).Select(_ => Gen.LargeStack(work)).ToList(); foreach (var t in all) t.Join(); }

    /// <summary>Reports every difference between VeloSim's usual model and the partners. Returns 1 if there is one.</summary>
    public static int Compare(Simulators sim, IEnumerable<long> seeds, string[] partners, double size, int jobs, string keep, string with = "")
    {
        if (partners.FirstOrDefault(p => !Simulators.Models.ContainsKey(p) && !Simulators.Others.Contains(p)) is { } unknown) throw new Failed($"unknown partner {unknown}");
        if (partners.Contains("four") && partners.Length > 1) throw new Failed("four needs its own designs, so run it alone");
        var todo = new ConcurrentQueue<long>(seeds); SortedDictionary<string, int> counts = new(StringComparer.Ordinal); var start = DateTime.UtcNow; var different = false;
        Threads(jobs, () =>
        {
            while (todo.TryDequeue(out var seed))
            {
                var found = InFolder(sim, seed, Design(seed, size, partners.Contains("four"), partners.Contains("icarus"), with), keep, f => sim.Compare(f, partners), r => r.Any(x => !x.Kind.StartsWith("same")));
                lock (counts)
                    foreach (var (partner, kind, detail) in found)
                    {
                        counts[$"{partner}: {kind}"] = counts.GetValueOrDefault($"{partner}: {kind}") + 1;
                        if (kind == "same") continue;
                        different |= kind is "DIFFERENT" or "lookup failed" || (with is "lookups" or "mixed-records" or "array-refs" or "names" or "system-functions" or "drivers") && !kind.StartsWith("same");
                        Console.WriteLine($"{seed} {partner} {kind} {Simulators.Brief(detail)}");
                    }
            }
        });
        Console.WriteLine(string.Join("; ", [.. counts.Select(c => $"{c.Key} {c.Value}"), $"{(DateTime.UtcNow - start).TotalSeconds:0} s"]));
        return different ? 1 : 0;
    }

    static readonly string[] Own = ["trace", "save", "check", "nofold"];
    static readonly string[] Certain = ["front end crashed", "generator crashed", "bad C++", "model crashed", "model failed", "DIFFERENT", "lookup failed", "system check failed", "driver check failed", "broke a constraint"];

    /// <summary>What is wrong with the design t.sv in this folder, in the groups that Nightly explains.</summary>
    static List<(string Group, string Text)> Judge(Simulators sim, string folder, long seed)
    {
        var four = seed % 5 == 0; var found = sim.Compare(folder, four ? "four" : seed % 5 == 1 ? "share" : Own[seed / 5 % Own.Length]); List<(string, string)> o = [];
        foreach (var (partner, kind, detail) in found.Where(f => f.Kind != "same"))
        {
            var where = partner == "velosim" ? "" : $"{partner} model: ";
            o.Add(Certain.Contains(kind) ? ("VELOSIM", $"{where}{kind} {Simulators.Brief(detail)}") : four && partner == "four" ? ("REFUSED", $"VeloSim's four-state model: {kind} {Simulators.Brief(detail)}") : ("CHECK", $"{where}{kind} {Simulators.Brief(detail)}"));
        }
        if (four || found.Any(f => f.Kind == "lookup failed")) return o;
        var first = File.ReadLines(Path.Combine(folder, "t.sv")).FirstOrDefault() ?? "";
        if (first.StartsWith(SystemChecks.Prefix, StringComparison.Ordinal) || DriverChecks.IsDesign(first)) return o;
        var (how, text) = sim.RunVerilator(folder);
        if (how != "ok") return o.Count > 0 && o[0].Item1 == "CHECK" ? [("REFUSED", $"VeloSim and Verilator: {o[0].Item2} / {how} {Simulators.Brief(text)}")] : [.. o, ("REFUSED", $"{how}: {Simulators.Brief(text)}")];
        if (found[0].Partner == "velosim") return o;
        if (text.Contains("RULE")) return [.. o, ("VERILATOR", "Verilator broke a constraint")];
        var usual = sim.RunModel(Path.Combine(folder, "model"), "checked").Text; var difference = Simulators.FirstDifference(usual, text);
        if (difference == "") return o;
        var slow = sim.RunVerilator(folder, "-O0");
        o.Add((slow.Kind == "ok" && Simulators.FirstDifference(usual, slow.Text) == "" ? "VERILATOR" : "CHECK", $"VeloSim differs from Verilator, {difference}"));
        return o;
    }

    /// <summary>
    /// Runs new designs for a limited time and sorts every difference by whose fault it is. Each design runs on VeloSim and Verilator, and
    /// on one more kind of VeloSim model, which changes from seed to seed. Every fifth compares a four-state with a two-state model instead.
    ///     VELOSIM    VeloSim's fault for certain: it crashes, writes C++ that doesn't compile, or two of its models differ
    ///     CHECK      VeloSim and Verilator differ, or only VeloSim refuses the design or takes too long. Read the design and the standard
    ///     VERILATOR  Verilator's fault for certain: without its optimizer it gives VeloSim's result
    ///     REFUSED    Verilator refuses the design or can't build it, or a four-state model refuses it. Only counted,
    ///                by who refuses it. refused.txt has the reasons
    /// Returns 1 if there is a VELOSIM or CHECK, 2 if nothing ran, and otherwise 0. keep gets those designs and summary.txt.
    /// </summary>
    public static int Nightly(Simulators sim, double minutes, int jobs, double size, long first, int count, string keep)
    {
        foreach (var (name, file) in new[] { ("VFE", sim.Vfe), ("READER", sim.Reader) }) if (!File.Exists(file)) throw new Failed($"set {name} in the environment");
        Directory.CreateDirectory(keep); var start = DateTime.UtcNow; var end = start.AddMinutes(minutes); Dictionary<string, int> counts = []; SortedDictionary<string, int> reasons = new(StringComparer.Ordinal); List<string> lines = [], refused = []; int done = 0; long next = first;
        void Say(string text) { Console.WriteLine(text); lines.Add(text); }
        Threads(jobs, () =>
        {
            while (DateTime.UtcNow < end && Interlocked.Increment(ref next) - 1 is var seed && seed < first + count)
            {
                var found = InFolder(sim, seed, Design(seed, size * (seed % 5 == 1 ? 3 : 1), seed % 5 == 0, false), keep, f => Judge(sim, f, seed), r => r.Any(x => x.Group is "VELOSIM" or "CHECK"));   // small designs rarely have equal instances
                lock (counts)
                {
                    done++;
                    foreach (var g in found.Count == 0 ? ["agree"] : found.Select(f => f.Group).Distinct()) counts[g] = counts.GetValueOrDefault(g) + 1;
                    foreach (var (group, text) in found)
                    {
                        if (group != "REFUSED") { Say($"{group} seed {seed}: {text}"); continue; }
                        refused.Add($"seed {seed}: {text}"); var who = text.Split(':')[0]; reasons[who] = reasons.GetValueOrDefault(who) + 1;
                    }
                }
            }
        });
        int Of(string g) => counts.GetValueOrDefault(g);
        Say($"{done} random designs from seed {first} in {(DateTime.UtcNow - start).TotalSeconds:0} s: {Of("agree")} agree, {Of("VELOSIM")} VeloSim's fault, {Of("CHECK")} to check, {Of("VERILATOR")} Verilator's fault, {Of("REFUSED")} refused{(reasons.Count == 0 ? "" : $" ({string.Join(", ", reasons.Select(x => $"{x.Key} {x.Value}"))})")}");
        File.WriteAllLines(Path.Combine(keep, "refused.txt"), refused);
        File.WriteAllText(Path.Combine(keep, "summary.txt"), string.Join("\n", lines) + "\n");
        return done == 0 ? 2 : Of("VELOSIM") + Of("CHECK") > 0 ? 1 : 0;
    }
}
