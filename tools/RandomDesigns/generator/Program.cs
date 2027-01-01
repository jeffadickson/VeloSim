using System.Globalization;
using System.Numerics;
using RandomDesigns;

const string Help = """
    Random SystemVerilog designs, and what to do with them. See tools/RandomDesigns/README.md.

    generator SEED [--size 1.0] [--four] [--plain] [--known-faults] [--with KINDS] > t.sv     one design
    generator SEED --count N --to FOLDER                                        N designs from SEED on, as FOLDER/SEED.sv
    generator compare FROM TO [--against verilator] [--size 0.3] [--jobs 4] [--out random-found] [--seeds 5,17] [--with KINDS]
    generator compare FROM TO --with drivers --against four                    check driver counts including X/Z and force
    generator compare FROM TO --with system-functions --against nofold           check Icarus extensions
    generator compare FROM TO --with names --against nofold                      check generated C++ identifiers
    generator compare FROM TO --with lookups --against nofold                    check table reads without Verilator
    generator compare FROM TO --with array-refs --against nofold                       check references into arrays and queues
    generator compare FROM TO --with mixed-records --against nofold                    include class handles in record checks
    generator nightly [--minutes 6] [--jobs N] [--size 0.3] [--first SEED] [--count N] [--out random-nightly]
    generator shrink FILE [--against verilator] [--jobs 4] [--limit 100] [--class]     --class only prints what goes wrong
    generator vary FILE SEED                                                    a variation of a small design
    generator own REPOSITORY FOLDER [--skip REGEX]                              one file for each testbench of a repository
    generator icarus FOLDER     what Icarus says about FOLDER/t.sv, in words that go around its known faults (left there as icarus.sv)
    generator arcilator FOLDER  whether Arcilator agrees on the modules of FOLDER/t.sv's testbench, and which ones it can't run (its files stay in FOLDER/arcilator)
    generator SEED --with hardware:cpu --gpu > gpu.sv                           the same hardware with a module that checks itself instead of a testbench
    generator gpu FROM TO [--with hardware:cpu] [--minutes 10] [--instances 1024] [--cycles 300000] [--backend vulkan] [--out random-gpu] [--mistake]
        runs these on the GPU and repeats failures on the processor. Ends with 0 (right), 1 (failures) or 2 (couldn't run, or time up)
    generator blame FOLDER --root ROOT [--against PARTNER] [--back 120] [--jobs 3]     which merge brought Hunter's failure in FOLDER
    generator reached FROM TO | FOLDER [--out reached] [--jobs 4] [--size 0.3] [--four] [--with KINDS] [--each] [--beside FOLDER]     which lines of
        VeloSim's generator these seeds, or the designs in FOLDER, reach. --each: how many lines each design adds. --beside: only what
        the run in that folder reached and this one didn't

    --with: kinds of code that each design should have, such as objects,buses. With "only" in front it has no others.
    --against: verilator, verilator-O0 (without its optimizer), icarus, arcilator (each module of the testbench by
    itself, best with --with hardware), trace (records waveforms), save (can save its state), nofold (keeps
    every wire), share (equal instances share their code), check (stops when skipped logic would have changed something), groups and
    groups2 (the same with made-up groups of logic), O3, vector (O3 with this processor's instructions), gcc, four (four-state, alone).
    """;

Dictionary<string, string> named = []; List<string> plain = []; string[] flags = ["--four", "--plain", "--known-faults", "--class", "--each", "--gpu", "--mistake"];
for (var i = 0; i < args.Length; i++)
    if (!args[i].StartsWith("--")) plain.Add(args[i]);
    else if (flags.Contains(args[i])) named[args[i]] = "";
    else if (i + 1 < args.Length) named[args[i]] = args[++i];
    else return Wrong($"{args[i]} needs a value");

string Text(string name, string other) { var v = named.GetValueOrDefault(name, other); named.Remove(name); return v; }
T Number<T>(string name, T other) where T : IParsable<T> => named.Remove(name, out var v) ? T.TryParse(v, CultureInfo.InvariantCulture, out var n) ? n : throw new Failed($"{name}: {v} is no number") : other;
bool Flag(string name) => named.Remove(name);
void Done() { if (named.Count > 0) throw new Failed($"can't use {string.Join(" ", named.Keys)}"); }
static int Wrong(string text) { Console.Error.WriteLine($"generator: {text}\n\n{Help}"); return 2; }
static long Seed(string s) => long.TryParse(s, out var n) ? n : throw new Failed($"{s} is no seed");

int Run()
{
    var against = Text("--against", "verilator");
    switch (plain)
    {
        case [var s] when BigInteger.TryParse(s, out var seed):
        {
            var size = Number("--size", 1.0); bool four = Flag("--four"), known = Flag("--known-faults"), easy = Flag("--plain"); var count = Number("--count", 0); string to = Text("--to", ""), with = Text("--with", ""); var gpu = Flag("--gpu"); Done();
            if (gpu) { Console.Write(Hardware.MakeGpu((long)seed, with)); return 0; }
            if (count == 0) { using var o = Console.OpenStandardOutput(); o.Write(System.Text.Encoding.UTF8.GetBytes(Gen.Make(seed, size, four, known, easy, with))); return 0; }
            if (to == "") throw new Failed("--count needs --to FOLDER");
            Directory.CreateDirectory(to);
            for (var i = 0; i < count; i++) File.WriteAllText(Path.Combine(to, $"{seed + i}.sv"), Gen.Make(seed + i, size, four, known, easy, with));
            return 0;
        }
        case ["compare", .. var range]:
        {
            var some = Text("--seeds", ""); var size = Number("--size", 0.3); var jobs = Number("--jobs", 4); string keep = Text("--out", "random-found"), with = Text("--with", ""); Done();
            var seeds = some != "" ? some.Split(',').Select(Seed) : range is [var a, var b] && Seed(a) is var first && Seed(b) is var last && last >= first ? Enumerable.Range(0, (int)(last - first + 1)).Select(i => first + i) : throw new Failed("compare FROM TO");
            return Runs.Compare(new(), seeds, against.Split(','), size, jobs, keep, with);
        }
        case ["nightly"]:
        {
            var minutes = Number("--minutes", 6.0); var jobs = Number("--jobs", Environment.ProcessorCount); var size = Number("--size", 0.3);
            var first = Number("--first", (DateTime.Now.Date - new DateTime(2025, 1, 1)).Days * 100_000L); var count = Number("--count", 99_999); var keep = Text("--out", "random-nightly"); Done();
            return Runs.Nightly(new(), minutes, jobs, size, first, count, keep);
        }
        case ["shrink", var file]:
        {
            var jobs = Number("--jobs", 4); var limit = Number("--limit", 100); var only = Flag("--class"); Done(); var shrinker = new Shrinker(new(), against);
            if (only) { var src = File.ReadAllText(file); Console.WriteLine(shrinker.ClassOf(src) ?? shrinker.WhyNothing(src)); } else shrinker.Shrink(file, jobs, limit);
            return 0;
        }
        case ["icarus", var folder]:
        {
            Done(); var (kind, text) = new Simulators().Icarus(folder);
            Console.Write(kind == "ok" ? text : $"{kind}\n{text}"); return kind == "ok" ? 0 : 1;
        }
        case ["arcilator", var folder]:
        {
            Done(); var (kind, text, left) = new Simulators().Arcilator(Path.GetFullPath(folder));
            Console.WriteLine($"{(kind == "ok" && text == "" ? "same" : kind == "ok" ? "different" : kind)}\n{text}"); foreach (var l in left) Console.WriteLine($"left out: {l}"); return kind == "ok" && text == "" ? 0 : 1;
        }
        case ["replay", var folder]: Done(); return Simulators.Replay(folder);
        case ["vary", var file, var s]: Done(); Console.Write(Variation.Of(File.ReadAllText(file), Seed(s))); return 0;
        case ["own", var repository, var to]: { var skip = named.Remove("--skip", out var v) ? v : null; Done(); OwnDesigns.Make(repository, to, skip); return 0; }
        case ["reached", .. var what]:
        {
            var jobs = Number("--jobs", 4); var size = Number("--size", 0.3); bool four = Flag("--four"), each = Flag("--each"); string to = Text("--out", "reached"), with = Text("--with", ""), beside = Text("--beside", ""); Done();
            List<(string, Func<string>)> designs = what switch
            {
                [var folder] => [.. Directory.GetFiles(folder, "*.sv").Order(StringComparer.Ordinal).Select(f => (Path.GetFileName(f), (Func<string>)(() => File.ReadAllText(f))))],
                [var a, var b] => [.. Enumerable.Range(0, (int)Math.Max(0, Seed(b) - Seed(a) + 1)).Select(i => (long)i + Seed(a)).Select(s => (s.ToString(), (Func<string>)(() => Gen.Make(s, size, four, false, false, with))))],
                _ => throw new Failed("reached FROM TO, or reached FOLDER"),
            };
            Reached.Count(new(), designs, four, jobs, to, each, beside); return 0;
        }
        case ["gpu", var a, var b]:
        {
            var minutes = Number("--minutes", 10.0); int instances = Number("--instances", 1024), cycles = Number("--cycles", 300000); string with = Text("--with", "hardware:cpu"), keep = Text("--out", "random-gpu"), backend = Text("--backend", ""); var mistake = Flag("--mistake"); Done();
            return new GpuRuns(new(), with, keep, minutes, instances, cycles, backend, mistake).Designs(Seed(a), Seed(b));
        }
        case ["blame", var folder]:
        {
            var root = Text("--root", ""); var back = Number("--back", 120); var jobs = Number("--jobs", 3); Done();
            if (root == "") throw new Failed("blame needs --root");
            new Blame(root, jobs).Find(folder, against, back); return 0;
        }
        default: return Wrong(args.Length == 0 ? "what to do?" : $"can't use {string.Join(" ", args)}");
    }
}

var code = 1;
Gen.LargeStack(() =>
{
    try { code = Run(); }
    catch (Failed e) { Console.Error.WriteLine($"generator: {e.Message}"); code = 2; }
    catch (Exception e) { Console.Error.WriteLine($"generator: {e}"); }
}).Join();
return code;
