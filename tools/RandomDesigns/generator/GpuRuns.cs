using System.Diagnostics;
using System.Globalization;

namespace RandomDesigns;

/// <summary>
/// Runs hardware that checks itself on a GPU, about a thousand copies of each design with random programs of their own, and repeats what fails on the processor.
/// Needs VFE, READER and GPU in the environment: the last is velosim-gpu-model (native/gpu/README.md), also a Windows program when this runs in WSL.
/// </summary>
public sealed class GpuRuns(Simulators sim, string kind, string keep, double minutes, int instances, int cycles, string backend, bool mistake)
{
    /// <summary>What an instance gave: whether it ended by itself, a hash of all outputs, cycles, the first cycle that failed, and its count of checks.</summary>
    readonly record struct Line(uint Seed, string Text, bool Ended, uint Failed, uint Checks)
    {
        public static Line Of(string text)
        {
            var p = text.Split(' ', StringSplitOptions.RemoveEmptyEntries); uint Hex(int i) => uint.Parse(p[i], NumberStyles.HexNumber);
            return p.Length >= 7 ? new(uint.Parse(p[0]), text.Trim(), p[1] != "0", Hex(5), Hex(6)) : throw new Failed($"not a result: {text}");
        }
        public bool Good => !Ended && Failed == 0 && Checks > 0;
        public string What => Ended ? "ended by itself" : Failed != 0 ? $"wrong in cycle {Failed - 1}" : Checks == 0 ? "never checked anything" : $"right ({Checks} checks)";
    }
    sealed class TimeUp() : Exception;

    readonly Stopwatch clock = Stopwatch.StartNew(); readonly string gpu = Environment.GetEnvironmentVariable("GPU") ?? "";
    readonly List<string> commands = []; string folder = "";

    string Run(int most, bool limited, params string[] command)
    {
        var left = (int)(minutes * 60 - clock.Elapsed.TotalSeconds); if (left < 1) throw new TimeUp();
        commands.Add(string.Join(" ", command.Select(x => x.Contains(' ') ? $"'{x}'" : x)));
        var r = Simulators.Sh(command, folder, Math.Min(left, most), limited);
        if (r.Code == Ran.Late && left <= most) throw new TimeUp();
        // The GPU program ends with 1 if an instance needs something that the GPU doesn't have.
        return r.Code == 0 ? r.Text : throw new Failed($"{Path.GetFileName(command[0])} ended with {(r.Code == Ran.Late ? "its time limit" : r.Code)}: {string.Join(" / ", r.Text.Split('\n', StringSplitOptions.RemoveEmptyEntries).TakeLast(4))}");
    }
    List<Line> Lines(string file) => [.. File.ReadLines(Path.Combine(folder, file)).Where(l => l.Trim() != "").Select(Line.Of)];
    Line OnProcessor(uint seed) { Run(600, true, "./processor", "1", $"{cycles}", $"{seed}", "again.txt"); return Lines("again.txt").Single(); }

    /// <summary>0: all right. 1: at least one failure, each with a line on the standard output. 2: it couldn't run, or not to the end.</summary>
    public int Designs(long first, long last)
    {
        if (gpu == "" || sim.Vfe == "" || sim.Reader == "") throw new Failed("gpu needs VFE, READER and GPU in the environment");
        if (instances < 1 || cycles < 1) throw new Failed("gpu needs --instances and --cycles above 0");
        int right = 0, wrong = 0, broken = 0; ulong checks = 0; var late = false;
        for (var seed = first; seed <= last && !late; seed++)
        {
            folder = sim.NewFolder($"gpu{seed}_"); commands.Clear();
            try
            {
                var (bad, count) = One(seed); checks += count;
                if (bad) { wrong++; Keep(seed, null); } else right++;
            }
            catch (TimeUp) { late = true; }
            catch (Exception e) { broken++; Console.WriteLine($"{seed} {kind} couldn't run: {e.Message}"); Keep(seed, e.Message); }
            finally { Remove(folder); }
        }
        Console.WriteLine($"GPU_RESULT {(wrong > 0 ? "FAIL" : late || broken > 0 ? "INCOMPLETE" : "PASS")} {right} designs right, {wrong} wrong, {broken} couldn't run{(late ? ", then the time was up" : "")}; {instances} copies of each for {cycles} cycles, {checks} checks, {clock.Elapsed.TotalSeconds:F0} s");
        return wrong > 0 ? 1 : late || broken > 0 ? 2 : 0;
    }

    /// <summary>Windows holds the files of a GPU program that was just stopped for a moment longer, also when this runs in WSL.</summary>
    static void Remove(string folder)
    {
        for (var i = 0; i < 20; i++)
        {
            try { Directory.Delete(folder, true); return; }
            catch (DirectoryNotFoundException) { return; }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException) { Thread.Sleep(250); }
        }
        Console.Error.WriteLine($"generator: {folder} couldn't be removed");
    }

    (bool Bad, ulong Checks) One(long seed)
    {
        var design = Hardware.MakeGpu(seed, kind);
        if (mistake)
        {
            const string Forward = "if (mv && mw && mop != LD && mrd == xrt) b = my;";
            if (!design.Contains(Forward)) throw new Failed("no place for a mistake"); design = design.Replace(Forward, "");
        }
        File.WriteAllText(Path.Combine(folder, "t.sv"), design);
        string[] front = sim.Vfe.EndsWith(".dll") ? [sim.Dotnet, sim.Vfe] : [sim.Vfe], compile = [sim.Cxx, "-std=c++26", "-w", "-I", Path.Combine(sim.Source, "native/compiler"), "test.cpp"];
        Run(120, true, [.. front, "--single-unit", "--top-module", "gpu", "--uhdm", "s.uhdm", "t.sv"]);
        Run(120, true, sim.Reader, "s.uhdm", "Vt.h", "--gpu-test", "test.cpp", "--gpu-seed", "seed", "--gpu-fail", "fail", "--gpu-count", "checks");
        Run(300, true, [.. compile, "-O2", "-o", "processor"]);
        Run(300, true, [.. compile, "-O3", "-DVELOSIM_ON_GPU", "-fno-vectorize", "-fno-slp-vectorize", "-fno-unroll-loops", "-mllvm", "-inline-threshold=1000000", "-S", "-emit-llvm", "-o", "test.ll"]);
        // Without the limit of memory, because a GPU's driver maps much more than it uses.
        string[] where = backend == "" ? [] : ["--backend", backend];
        Run(900, false, [gpu, "test.ll", "--instances", $"{instances}", "--cycles", $"{cycles}", "--seed", "1", "--registers", "64", "--results", "gpu.txt", .. where]);
        var all = Lines("gpu.txt"); if (all.Count != instances) throw new Failed($"{all.Count} results of {instances}");
        // What fails, but not thousands of times the same, and a few others, because a GPU could also give a wrong value that no check sees.
        var bad = all.Where(l => !l.Good).ToList(); List<string> both = [], only = [];
        foreach (var g in bad.Take(5).Concat(all.Where(l => l.Good).Where((_, i) => i % Math.Max(1, instances / 6) == 0).Take(6)))
        {
            var p = OnProcessor(g.Seed); if (g.Good && p.Text == g.Text) continue;
            var same = p.Text == g.Text; (same ? both : only).Add(g.Text); 
            Console.WriteLine($"{seed} {kind} {(same ? "fails on both" : "fails only on the GPU")}, copy {g.Seed}: cycle {(g.Failed != 0 ? $"{g.Failed - 1}" : "-")}, GPU {g.What}, processor {p.What}");
            File.AppendAllText(Path.Combine(folder, "both.txt"), $"GPU       {g.Text}\nprocessor {p.Text}\n");
        }
        if (bad.Count > 5) Console.WriteLine($"{seed} {kind} {bad.Count} of {instances} copies fail in all");
        return (bad.Count > 0 || both.Count + only.Count > 0, all.Aggregate(0UL, (n, l) => n + l.Checks));
    }

    /// <summary>Everything that is needed to see it again, in a folder named after the seed.</summary>
    void Keep(long seed, string? why)
    {
        var to = Path.Combine(keep, $"{seed}"); Directory.CreateDirectory(to);
        foreach (var name in new[] { "t.sv", "test.cpp", "Vt.h", "gpu.txt", "both.txt" }) if (Path.Combine(folder, name) is var from && File.Exists(from)) File.Copy(from, Path.Combine(to, name), true);
        // Only the generator's folder is searched for changes: the whole repository takes minutes on a Windows drive under WSL.
        string commit;
        try
        {
            commit = Simulators.Sh(["git", "-C", sim.Source, "rev-parse", "HEAD"], folder, 20, false) is { Code: 0 } r ? r.Text.Trim() : "unknown";
            if (Simulators.Sh(["git", "-C", sim.Source, "diff", "--quiet", "HEAD", "--", "native/compiler"], folder, 20, false).Code == 1) commit += " with changes in native/compiler";
        }
        catch (System.ComponentModel.Win32Exception) { commit = "unknown"; }
        File.WriteAllLines(Path.Combine(to, "about.txt"), [$"design {seed} {kind}{(mistake ? " with a planted mistake" : "")}", $"VeloSim {commit}", .. why == null ? Array.Empty<string>() : [$"couldn't run: {why}"], "", .. commands]);
    }
}
