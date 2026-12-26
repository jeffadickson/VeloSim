namespace RandomDesigns;

/// <summary>
/// Finds the merge that brought a failure of Hunter's, by building older versions of VeloSim and the front end. A version is what the main
/// branches of both repositories were at one time, because some changes only work as a pair. The oldest version is tried first: most
/// failures of random designs were always there. Builds are kept in ROOT/versions, by what they were built from, so the next failure needs few new ones.
/// </summary>
public sealed class Blame
{
    static readonly string[] Repositories = ["VeloSim", "velosim-frontend"];
    const int Keep = 12;   // programs of each kind
    readonly string root, all; readonly int jobs; readonly string[] newest;

    static Ran Git(string folder, params string[] command) => Simulators.Sh(["git", "-C", folder, .. command], folder, 600, false);

    public Blame(string root, int jobs)
    {
        this.root = root = Path.GetFullPath(root); this.jobs = jobs; all = Path.Combine(root, "versions"); Directory.CreateDirectory(all);
        newest = File.ReadAllText(Path.Combine(root, "built")).Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
        foreach (var d in Directory.GetDirectories(all)) if (File.Exists(Path.Combine(d, "failed"))) Directory.Delete(d, true);   // a build may have failed for a reason that is gone
        foreach (var r in (string[])["RailwayForge", "LogForge", .. Repositories])   // clones of their own, because Hunter runs from the others
            if (!Directory.Exists(Path.Combine(all, r, ".git")) && Simulators.Sh(["git", "clone", "-q", "--shared", Path.Combine(root, "src", r), Path.Combine(all, r)], all, 600, false) is { Code: not 0 } bad) throw new Failed(bad.Text);
    }

    string Src(int i) => Path.Combine(root, "src", Repositories[i]);

    /// <summary>Pairs of commits, the oldest first. The last one is what Hunter runs.</summary>
    List<string[]> Pairs(int back)
    {
        List<(long Time, int Order, int I, string Commit)> merges = [];
        for (var i = 0; i < 2; i++) merges.AddRange(Git(Src(i), "log", "--first-parent", "--format=%ct %H", "-300", newest[i]).Text.Trim().Split('\n').Select((l, k) => (long.Parse(l.Split(' ')[0]), -k, i, l.Split(' ')[1])));
        string?[] pair = [null, null]; List<string[]> pairs = [];
        foreach (var m in merges.Order()) { pair[m.I] = m.Commit; if (pair is [{ } a, { } b]) pairs.Add([a, b]); }
        return [.. pairs.TakeLast(back + 1)];
    }

    string Tree(int i, string commit, params string[] paths) => string.Join("-", paths.Select(p => Git(Src(i), "rev-parse", "-q", "--verify", $"{commit}:{p}")).Where(r => r.Code == 0).Select(r => r.Text[..10]));

    /// <summary>The folder of a build, made now if it isn't there. Null if it can't be made.</summary>
    string? Made(string name, Func<string, bool> make)
    {
        var folder = Path.Combine(all, name); var failed = Path.Combine(folder, "failed");
        if (File.Exists(failed)) return null;
        if (!Directory.Exists(folder))
        {
            var part = folder + ".part";
            if (Directory.Exists(part)) Directory.Delete(part, true);
            Directory.CreateDirectory(part);
            if (!make(part)) File.WriteAllText(Path.Combine(part, "failed"), "");
            Directory.Move(part, folder);
            foreach (var old in Directory.GetDirectories(all, name[..2] + "*").OrderBy(Directory.GetLastWriteTimeUtc).SkipLast(Keep)) Directory.Delete(old, true);
            if (File.Exists(failed)) return null;
        }
        Directory.SetLastWriteTimeUtc(folder, DateTime.UtcNow);
        return folder;
    }

    bool Build(string what, string[] pair)
    {
        for (var i = 0; i < 2; i++) if (Git(Path.Combine(all, Repositories[i]), "checkout", "-q", "-f", "--detach", pair[i]) is { Code: not 0 } bad) throw new Failed(bad.Text);
        var r = Simulators.Sh(["bash", Path.Combine(Simulators.Tools, "../Hunter/build.sh"), what, all, Path.Combine(all, "build"), jobs.ToString()], all, 4 * 3600, false);
        File.WriteAllText(Path.Combine(all, $"build-{what}.log"), r.Text); return r.Code == 0;
    }

    static string Program(string build) => Directory.GetFiles(build, "velosim_csharp_uhdm", SearchOption.AllDirectories)[0];
    const string Front = "velosim-frontend/csharp/src/Vfe.Cli/bin/Release/net11.0";

    /// <summary>The simulators of this version, or null if it doesn't build.</summary>
    Simulators? Of(string[] pair)
    {
        var work = Path.Combine(all, "work");
        if (pair.SequenceEqual(newest)) return new() { Vfe = Path.Combine(root, "src", Front, "vfe-cs.dll"), Source = Src(0), Reader = Program(Path.Combine(root, "build")), Work = work };
        var f = Made("f-" + Tree(1, pair[1], "csharp"), part => Build("front", pair) && Simulators.Sh(["cp", "-r", Path.Combine(all, Front) + "/.", part], all, 600, false).Code == 0);
        var s = f is null ? null : Made("s-" + Tree(0, pair[0], "native/compiler", "tools/M10Qualification"), part =>
            Simulators.Sh(["bash", "-c", "set -o pipefail; git -C \"$0\" archive \"$1\" native/compiler tools/M10Qualification | tar -x -C \"$2\"", Src(0), pair[0], part], all, 600, false).Code == 0);
        var r = s is null ? null : Made($"r-{Tree(0, pair[0], "native", "cmake", "external", "CMakeLists.txt")}-{Tree(1, pair[1], "cpp")}", part =>
        {
            if (!Build("reader", pair)) return false;
            var p = Program(Path.Combine(all, "build")); File.Copy(p, Path.Combine(part, "velosim_csharp_uhdm")); return true;
        });
        return r is null ? null : new() { Vfe = Path.Combine(f!, "vfe-cs.dll"), Source = s!, Reader = Path.Combine(r, "velosim_csharp_uhdm"), Work = work };
    }

    /// <summary>
    /// The last version without the fault and the first with it, as positions. Without the first if the fault was always there.
    /// state: "fault", another class, or null if the version doesn't build.
    /// </summary>
    public static (int? Before, int Since) Search(int count, Func<int, string?> state)
    {
        var first = Enumerable.Range(0, count - 1).Cast<int?>().FirstOrDefault(i => state(i!.Value) is not null) ?? count - 1;
        if (state(first) == "fault") return (null, first);
        int lo = first, hi = count - 1;
        while (hi - lo > 1)
        {
            var middle = (lo + hi) / 2;
            if (Enumerable.Range(lo + 1, hi - lo - 1).OrderBy(i => Math.Abs(i - middle)).Cast<int?>().FirstOrDefault(i => state(i!.Value) is not null) is not { } i) break;   // nothing between them builds
            if (state(i) == "fault") hi = i; else lo = i;
        }
        return (lo, hi);
    }

    /// <summary>Writes since.txt into a folder with small.sv or t.sv.</summary>
    public void Find(string folder, string partner, int back)
    {
        var design = File.ReadAllText(new[] { "small.sv", "t.sv" }.Select(n => Path.Combine(folder, n)).First(File.Exists)); var pairs = Pairs(back); Dictionary<int, string?> known = [];
        string? Look(int i)
        {
            if (known.TryGetValue(i, out var k)) return k;
            var sim = Of(pairs[i]); k = sim is null ? null : new Shrinker(sim, partner).ClassOf(design) ?? "nothing";
            Console.WriteLine($"{i - pairs.Count + 1} {pairs[i][0][..8]} {pairs[i][1][..8]} {k ?? "does not build"}"); return known[i] = k;
        }
        string Name(int i, int k) => $"{Repositories[k]} {Git(Src(k), "show", "-s", "--date=format:%Y-%m-%d %H:%M", "--format=%h of %cd, %s (%b)", pairs[i][k]).Text.Trim().Split('\n')[0].TrimEnd(')')})";
        var fault = Look(pairs.Count - 1); string text;
        if (fault is null or "same" or "nothing") text = "It is not known since when: the newest version doesn't show it when tried again.";
        else
        {
            var (lo, hi) = Search(pairs.Count, i => Look(i) is var x && x == fault ? "fault" : x);
            if (lo is not { } before) text = hi == pairs.Count - 1 ? "It is not known since when: no older version could be built, see ROOT/versions/build-*.log." : $"It was there {pairs.Count - 1 - hi} merges ago already: {Name(hi, 0)}.";
            else
            {
                List<string> changed = [];
                for (var j = before + 1; j <= hi; j++) for (var k = 0; k < 2; k++) if (pairs[j][k] != pairs[j - 1][k]) changed.Add(Name(j, k));
                text = $"Since {(changed.Count > 1 ? "one of these merges, because those between do not build: " : "")}{string.Join("; ", changed)}. Before it: {(Look(before) == "same" ? "right" : Look(before))}.";
            }
        }
        File.WriteAllText(Path.Combine(folder, "since.txt"), text + "\n"); Console.WriteLine(text);
    }
}
