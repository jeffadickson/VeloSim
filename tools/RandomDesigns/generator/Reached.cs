using System.Collections.Concurrent;
using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>
/// Counts which lines of VeloSim's code generator designs reach. READER has to be one that counts, see README.md. The folder keeps
/// lines.txt, every line and whether a design has reached it, so that later runs add to it.
/// </summary>
public static class Reached
{
    static readonly string[][] Ways = [[], ["--trace"], ["--save-state"], ["--no-fold-wires"], ["--share-code", "0"], ["--skip-clocked", "--random-groups", "7"], ["--learn-groups"]];

    /// <summary>For each line of each file whether it ran, and the lines on which functions begin.</summary>
    sealed record Counts(Dictionary<(string File, int Line), bool> Lines, Dictionary<string, SortedList<int, string>> Functions);

    static Counts Read(Simulators sim, string[] raw, string folder)
    {
        var data = Path.Combine(folder, "all.profdata"); string tail = Regex.Match(sim.Cxx, @"-\d+$").Value;
        void Must(Ran r) { if (r.Code != 0) throw new Failed($"can't read the counts. Was READER built with -fprofile-instr-generate -fcoverage-mapping?\n{r.Text}"); }
        Must(Simulators.Sh([$"llvm-profdata{tail}", "merge", "-sparse", .. raw, "-o", data], folder, 600, false));
        var r = Simulators.Sh([$"llvm-cov{tail}", "export", "--format=lcov", sim.Reader, $"-instr-profile={data}"], folder, 600, false); Must(r); Counts c = new([], []); var file = "";
        foreach (var l in r.Text.Split('\n'))
            if (l.StartsWith("SF:")) { file = l[3..].Contains("/native/compiler/") && !l.EndsWith(".hpp") && !l.EndsWith(".h") ? l[3..] : ""; if (file != "") c.Functions.TryAdd(file, []); }
            else if (file == "") continue;
            else if (l.StartsWith("DA:")) { var x = l[3..].Split(','); var at = (file, int.Parse(x[0])); c.Lines[at] = c.Lines.GetValueOrDefault(at) || x[1] != "0"; }
            else if (l.StartsWith("FN:") && l.Split(',', 2) is [var first, var name] && !Regex.IsMatch(name, @"\$_|Ul.*E\d*_|^_ZZ|[CD][0-2]E")) c.Functions[file].TryAdd(int.Parse(first[3..]), name.Split(':')[^1]);   // no lambdas or constructors
        // Lines that only refuse a design, and braces, say nothing.
        foreach (var f in c.Functions.Keys)
        {
            var text = File.ReadAllLines(f);
            for (var i = 0; i < text.Length; i++) if (text[i].Trim(' ', '{', '}') == "" || Regex.IsMatch(text[i], @"\b(fail|unsupported|throw)\b")) c.Lines.Remove((f, i + 1));
        }
        return c;
    }

    static Dictionary<(string, int), bool> Load(string folder) => File.Exists(Path.Combine(folder, "lines.txt"))
        ? File.ReadLines(Path.Combine(folder, "lines.txt")).Select(l => l.Split(' ')).ToDictionary(x => (x[0], int.Parse(x[1])), x => x[2] == "1") : [];

    /// <summary>each: prints how many lines each design adds. beside: the folder of another run, to list what only that one reached.</summary>
    public static void Count(Simulators sim, List<(string Name, Func<string> Text)> designs, bool four, int jobs, string to, bool each, string beside)
    {
        to = Path.GetFullPath(to); Directory.CreateDirectory(to); var todo = new ConcurrentQueue<(string Name, Func<string> Text)>(designs); var all = Load(to); Dictionary<string, SortedList<int, string>> functions = []; List<string> bad = [];
        var pool = Path.Combine(to, "raw"); if (Directory.Exists(pool)) Directory.Delete(pool, true); Directory.CreateDirectory(pool); double plain = 0; var start = DateTime.UtcNow;
        void Add(Counts c, string name)
        {
            lock (all)
            {
                var before = all.Count(l => l.Value); foreach (var (at, ran) in c.Lines) all[at] = ran || all.GetValueOrDefault(at);
                foreach (var (f, names) in c.Functions) functions[f] = names; if (name != "") Console.WriteLine($"{name} {all.Count(l => l.Value) - before}");
            }
        }
        var threads = Enumerable.Range(0, jobs).Select(_ => Gen.LargeStack(() =>
        {
            while (todo.TryDequeue(out var design))
            {
                var folder = sim.NewFolder("reached_");
                try
                {
                    File.WriteAllText(Path.Combine(folder, "t.sv"), design.Text());
                    if (sim.Elaborate(folder) is not null) { lock (bad) bad.Add(design.Name); continue; }
                    var clock = System.Diagnostics.Stopwatch.StartNew(); var profile = each ? Path.Combine(folder, "%p.profraw") : Path.Combine(pool, $"%{jobs}m.profraw");
                    foreach (var way in four ? [["--four-state"]] : Ways)
                    {
                        File.Delete(Path.Combine(folder, "Vt.h"));
                        if (Simulators.Sh([sim.Reader, "s.uhdm", "Vt.h", "--settle-reads", "--no-assert-case", .. way], folder, 200, true, ("LLVM_PROFILE_FILE", profile)).Code != 0) lock (bad) bad.Add(design.Name);
                    }
                    lock (bad) plain += clock.Elapsed.TotalSeconds;
                    if (each) Add(Read(sim, Directory.GetFiles(folder, "*.profraw"), folder), design.Name);
                }
                finally { Directory.Delete(folder, true); }
            }
        })).ToList();
        foreach (var t in threads) t.Join();
        if (!each) Add(Read(sim, Directory.GetFiles(pool), to), "");
        File.WriteAllLines(Path.Combine(to, "lines.txt"), all.OrderBy(l => l.Key.Item1, StringComparer.Ordinal).ThenBy(l => l.Key.Item2).Select(l => $"{l.Key.Item1} {l.Key.Item2} {(l.Value ? 1 : 0)}"));

        var others = beside == "" ? null : Load(beside); var missed = all.Where(l => !l.Value && (others is null || others.GetValueOrDefault(l.Key))).Select(l => l.Key).ToList();
        string Function((string File, int Line) at) => functions.GetValueOrDefault(at.File)?.LastOrDefault(f => f.Key <= at.Line).Value ?? "?";
        var parts = missed.GroupBy(l => (File: Path.GetFileName(l.Item1), Name: Function(l))).OrderByDescending(g => g.Count()).Take(60).ToList();
        var names = parts.Count == 0 ? [] : Simulators.Sh([$"llvm-cxxfilt{Regex.Match(sim.Cxx, @"-\d+$").Value}", "-p", .. parts.Select(p => p.Key.Name)], to, 60, false).Text.Split('\n');
        for (var i = 0; i < parts.Count; i++) Console.WriteLine($"{parts[i].Count(),5} {parts[i].Key.File}:{parts[i].Min(l => l.Item2)} {Regex.Match(names[i], @"(\w+)(\[abi:cxx11\])?(<.*>)?(\(.*\))?( const)?$").Groups[1].Value}");
        Console.WriteLine($"{all.Count(l => l.Value)} of {all.Count} lines reached, {100.0 * all.Count(l => l.Value) / Math.Max(1, all.Count):0.0}%{(others is null ? "" : $"; {missed.Count} more by {beside}")}. "
            + $"{designs.Count} designs in {(DateTime.UtcNow - start).TotalSeconds:0} s, {plain / Math.Max(1, designs.Count):0.0} s of the generator for each; refused: {bad.Distinct().Count()}{(bad.Count > 0 ? $" ({string.Join(", ", bad.Distinct().Take(8))})" : "")}");
    }
}
