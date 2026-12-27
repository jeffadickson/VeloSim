using System.Collections.Concurrent;
using System.Diagnostics;
using System.Globalization;
using System.Numerics;

namespace RandomDesigns;

/// <summary>
/// Looks for designs that reach code of VeloSim's generator which no earlier one reached, keeps them, and varies these more often than
/// others. It changes the random choices from which a design was made, so that the result is legal like any design of the generator, or
/// the text. READER has to be one built with cover.cpp, which writes down the branches that ran. Each kept design is in OUT/kept as
/// NAME.sv with its choices in NAME.choices, and OUT/branches has a byte for each branch, so that a later run goes on from there.
/// </summary>
public static class Explore
{
    static readonly string[][] Ways = [[], ["--trace"], ["--save-state"], ["--no-fold-wires"], ["--share-code", "0"], ["--skip-clocked", "--random-groups", "7"]];

    sealed record Kept(string Name, List<BigInteger> Choices, double Size, string Text) { public int Tried, Gave; }

    static List<BigInteger> Load(string file) => [.. File.ReadAllText(file).Split(' ', StringSplitOptions.RemoveEmptyEntries).Select(x => BigInteger.Parse("0" + x, NumberStyles.HexNumber))];

    static List<BigInteger> Change(Random r, List<BigInteger> old, List<BigInteger> other)
    {
        List<BigInteger> c = [.. old]; int At(int n) => n < 2 ? 0 : r.Next(n);
        switch (r.Next(4))
        {
            case 0: c.RemoveRange(At(c.Count), 0); return c[..Math.Max(1, At(c.Count))];   // the rest anew
            case 1: { int from = At(c.Count), n = Math.Min(r.Next(1, 200), c.Count - from); c.RemoveRange(from, n); return c; }
            case 2: { int from = At(other.Count), n = Math.Min(r.Next(1, 400), other.Count - from); c.InsertRange(At(c.Count), other.GetRange(from, n)); return c; }
            default: for (var n = 1 << r.Next(6); n > 0; n--) c[At(c.Count)] = r.Next(4) == 0 ? r.Next(4) : new BigInteger(r.NextInt64()); return c;
        }
    }

    /// <summary>
    /// how2 is `blind` (only new random designs, for comparison), `mix` (new ones, with more of the kinds and sizes that lately gave most for their time) or
    /// `vary` (varies designs that gave something, small ones first).
    /// </summary>
    public static void Run(Simulators sim, long first, double minutes, int jobs, double size, string to, string how2)
    {
        to = Path.GetFullPath(to); var folder = Path.Combine(to, "kept"); Directory.CreateDirectory(folder); var map = Path.Combine(to, "branches"); var seen = File.Exists(map) ? File.ReadAllBytes(map) : [];
        List<Kept> kept = [.. Directory.GetFiles(folder, "*.choices").Order(StringComparer.Ordinal).Select(f => new Kept(Path.GetFileNameWithoutExtension(f), Load(f), size, File.ReadAllText(Path.ChangeExtension(f, ".sv"))))];
        bool blind = how2 != "vary", mix = how2 == "mix"; var arms = new Dictionary<string, (double Gave, double Took)>(); var decayed = 0.0;
        string Arm(Random r, IEnumerable<string> names)   // by the square of what it gave for its time
        {
            var all = names.Select(n => (Name: n, Worth: Math.Pow((arms.GetValueOrDefault(n).Gave + 1) / (arms.GetValueOrDefault(n).Took + 10), 2))).ToList(); var at = r.NextDouble() * all.Sum(a => a.Worth);
            foreach (var a in all) if ((at -= a.Worth) <= 0) return a.Name;
            return all[^1].Name;
        }
        long next = first; int tried = 0, refused = 0, crashed = 0; var clock = Stopwatch.StartNew(); double told = 0; var how = new ConcurrentDictionary<string, (int Tried, int Kept)>();
        void Tell() => Console.WriteLine($"{clock.Elapsed.TotalMinutes:0.0} min: {tried} designs, {refused} refused by the front end, {seen.Count(b => b != 0)} of {seen.Length} branches, {kept.Count} kept; " + string.Join(", ", how.OrderBy(h => h.Key, StringComparer.Ordinal).Select(h => $"{h.Key} {h.Value.Kept} of {h.Value.Tried}")));
        var threads = Enumerable.Range(0, jobs).Select(_ => Gen.LargeStack(() =>
        {
            while (clock.Elapsed.TotalMinutes < minutes)
            {
                var seed = Interlocked.Increment(ref next) - 1; var r = new Random((int)(seed * 7919 % int.MaxValue)); Kept? from = null, other = null; var kind = "new";
                if (!blind) lock (kept) if (kept.Count > 20 && r.Next(5) > 0)
                {
                    // Designs that gave something before, and those that were hardly tried, come first.
                    from = Enumerable.Range(0, 6).Select(_ => kept[r.Next(kept.Count)]).MaxBy(k => (k.Gave + 1.0) / (k.Tried + 1.0) / (k.Text.Length + 5000))!; other = kept[r.Next(kept.Count)]; from.Tried++;
                }
                var mine = size; var with = ""; string[] used = [];
                if (mix && r.Next(4) > 0) lock (kept) { used = [Arm(r, ["0.15", "0.3", "0.6"]), Arm(r, Gen.Styles), Arm(r, Gen.Styles)]; mine = double.Parse(used[0], CultureInfo.InvariantCulture); with = $"{used[1]},{used[2]}"; kind = "steered"; }
                if (how2 == "vary" && r.Next(2) == 0) mine = 0.15;
                var took = Stopwatch.StartNew(); var gave = 0;
                string text; List<BigInteger> choices;
                try
                {
                    if (from is not null && r.Next(4) == 0) { kind = "text"; choices = from.Choices; text = Variation.Of(from.Text, seed); }
                    else { if (from is not null) kind = "choices"; var c = from is null ? new Choices(seed) : new Choices(Change(r, from.Choices, other!.Choices), seed); text = new Gen(c, seed, mine, false, false, false, with).Design(); choices = c.Made; }
                }
                catch (Exception e) when (e is not Failed) { Interlocked.Increment(ref crashed); continue; }   // choices that the generator can't use
                var work = sim.NewFolder("explore_");
                try
                {
                    File.WriteAllText(Path.Combine(work, "t.sv"), text); Interlocked.Increment(ref tried); how.AddOrUpdate(kind, (1, 0), (_, h) => (h.Tried + 1, h.Kept));
                    if (sim.Elaborate(work) is not null) { Interlocked.Increment(ref refused); continue; }
                    var added = 0; var cover = Path.Combine(work, "cover");
                    foreach (var way in new[] { Ways[0], Ways[1 + (int)(seed % (Ways.Length - 1))] })
                    {
                        File.Delete(Path.Combine(work, "Vt.h")); File.Delete(cover);
                        Simulators.Sh([sim.Reader, "s.uhdm", "Vt.h", "--settle-reads", "--no-assert-case", .. way], work, 200, true, ("COVER_FILE", cover));
                        if (!File.Exists(cover)) continue;
                        var ran = File.ReadAllBytes(cover);
                        lock (kept) { if (seen.Length != ran.Length) seen = new byte[ran.Length]; for (var i = 0; i < ran.Length; i++) if (ran[i] != 0 && seen[i] == 0) { seen[i] = 1; added++; } }
                    }
                    gave = added;
                    if (added == 0) continue;
                    how.AddOrUpdate(kind, (0, 1), (_, h) => (h.Tried, h.Kept + 1)); var name = $"{seed}";
                    lock (kept) { if (from is not null) from.Gave++; kept.Add(new(name, choices, size, text)); }
                    File.WriteAllText(Path.Combine(folder, name + ".sv"), text); File.WriteAllText(Path.Combine(folder, name + ".choices"), string.Join(' ', choices.Select(c => c.ToString("x").TrimStart('0') is var x && x == "" ? "0" : x)));
                }
                finally
                {
                    Directory.Delete(work, true);
                    lock (kept)
                    {
                        foreach (var a in used) { var (g, t) = arms.GetValueOrDefault(a); arms[a] = (g + (gave > 0 ? 1 : 0), t + took.Elapsed.TotalSeconds); }
                        if (clock.Elapsed.TotalMinutes - decayed >= 2) { decayed = clock.Elapsed.TotalMinutes; foreach (var a in arms.Keys.ToList()) arms[a] = (arms[a].Gave * 0.9, arms[a].Took * 0.9); }
                    }
                }
                lock (kept) if (clock.Elapsed.TotalMinutes - told >= 1) { told = clock.Elapsed.TotalMinutes; Tell(); File.WriteAllBytes(map, seen); }
            }
        })).ToList();
        foreach (var t in threads) t.Join();
        Tell(); File.WriteAllBytes(map, seen); if (mix) Console.WriteLine("most for their time: " + string.Join(", ", arms.OrderByDescending(a => (a.Value.Gave + 1) / (a.Value.Took + 10)).Take(10).Select(a => $"{a.Key} {a.Value.Gave:0.0} in {a.Value.Took:0} s"))); if (crashed > 0) Console.WriteLine($"{crashed} lists of choices gave no design");
    }
}
