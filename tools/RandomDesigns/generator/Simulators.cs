using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>What a program gave: its exit code (Late after its time limit, above 128 after a signal) and all of its output.</summary>
public readonly record struct Ran(int Code, string Text)
{
    public const int Late = -99;
    public bool Crashed => Code > 100;
}

/// <summary>The result of one partner of a comparison. Kind is "same", "DIFFERENT" or a class of failure.</summary>
public readonly record struct Found(string Partner, string Kind, string Detail);

/// <summary>A kind of VeloSim model: options of its generator and of the C++ compiler, and which version of the settled logic runs.</summary>
public sealed record Model(string[] Options, string[] Flags, string Settle);

/// <summary>
/// Builds and runs designs with VeloSim, Verilator and Icarus. Set in the environment:
///     VFE        the front end, .../vfe-cs or .../vfe-cs.dll
///     READER     the generator of VeloSim, .../velosim_csharp_uhdm
///     VERILATOR  Verilator 5.050, .../bin/verilator (only for comparisons with Verilator)
///     CXX        clang++ with C++26, by default clang++-19
///     DOTNET     the .NET 11 program, by default dotnet
///     VELOSIM_SOURCE  the VeloSim checkout with the headers, by default the one that holds this program
///     WORK       a folder for scratch files and compiled headers, by default a folder in the system's temporary folder
/// </summary>
public sealed partial class Simulators
{
    static string Env(string name, string other) => Environment.GetEnvironmentVariable(name) is { Length: > 0 } v ? v : other;

    /// <summary>The folder tools/RandomDesigns. This program is in generator/bin/Release/net11.0.</summary>
    public static readonly string Tools = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "../../../.."));

    public string Vfe = Env("VFE", ""), Reader = Env("READER", ""), Verilator = Env("VERILATOR", "verilator"), Cxx = Env("CXX", "clang++-19"), Dotnet = Env("DOTNET", "dotnet"),
        Source = Env("VELOSIM_SOURCE", Path.GetFullPath(Path.Combine(Tools, "../.."))), Work = Path.GetFullPath(Env("WORK", Path.Combine(Path.GetTempPath(), "velosim-random")));
    /// <summary>For one run of a model.</summary>
    public int RunSeconds = 30;

    string Runtime => Path.Combine(Source, "native/compiler");
    static readonly string[] Clocked = ["-DVS_TIMING_LOOP=1", "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL"];

    public static readonly Dictionary<string, Model> Models = new()
    {
        ["trace"] = new(["--trace"], ["-O0", "-DVS_TRACE=1"], "checked"), ["save"] = new(["--save-state"], ["-O0"], "plain"),
        ["nofold"] = new(["--no-fold-wires"], ["-O0"], "checked"), ["share"] = new(["--share-code", "0"], ["-O0"], "checked"),
        ["check"] = new([], ["-O0", "-DVELOSIM_CHECK_SETTLE"], "plain"),
        ["groups"] = new(["--random-groups", "1"], ["-O0", "-DVELOSIM_CHECK_SETTLE"], "checked"),
        ["groups2"] = new(["--random-groups", "2"], ["-O0", "-DVELOSIM_CHECK_SETTLE"], "checked"),
        ["O3"] = new([], ["-O3"], "plain"), ["vector"] = new([], ["-O3", "-march=native"], "plain"), ["gcc"] = new([], ["-O3", "-march=native"], "plain"),
        ["four"] = new(["--four-state"], ["-O0"], "checked"),
    };
    public static readonly string[] Others = ["verilator", "verilator-O0", "icarus", "arcilator"];
    static readonly Model Base = new([], ["-O0"], "checked");

    /// <summary>Runs a program. limited: with at most 4 GiB of memory, for one compiler or model.</summary>
    public static Ran Sh(IEnumerable<string> command, string folder, int seconds, bool limited = true, params (string, string)[] more)
    {
        string[] all = limited ? ["prlimit", $"--as={4L << 30}", "--core=0", .. command] : [.. command];
        var info = new ProcessStartInfo(all[0], all[1..]) { WorkingDirectory = folder, RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (var (name, value) in more) info.Environment[name] = value;
        using var p = Process.Start(info)!;
        p.StandardInput.Close(); Task<string> o = p.StandardOutput.ReadToEndAsync(), e = p.StandardError.ReadToEndAsync();
        if (!p.WaitForExit(TimeSpan.FromSeconds(seconds))) { p.Kill(true); p.WaitForExit(); return new(Ran.Late, "TIMEOUT"); }
        return new(p.ExitCode, o.Result + e.Result);
    }

    public string NewFolder(string prefix) { Directory.CreateDirectory(Work); var f = Path.Combine(Work, prefix + Path.GetRandomFileName()); Directory.CreateDirectory(f); return f; }

    static bool Imports(string folder) => File.ReadAllText(Path.Combine(folder, "t.sv")).Contains("\"DPI-C\"");
    static string[] Imported(string folder) => Imports(folder) ? [Path.Combine(Tools, "c_functions.cpp")] : [];

    /// <summary>Runs make unless the file ready is there. Other threads and other runs wait for it.</summary>
    static void Once(string ready, Action make)
    {
        if (File.Exists(ready)) return;
        Directory.CreateDirectory(Path.GetDirectoryName(ready)!);
        for (; ; Thread.Sleep(100))
        {
            FileStream alone;
            try { alone = new(ready + ".lock", FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); } catch (IOException) { continue; }
            using (alone) { if (!File.Exists(ready)) { make(); File.WriteAllText(ready, ""); } }
            return;
        }
    }

    /// <summary>A g++ that knows C++26, which models are written in: version 14 or newer.</summary>
    static readonly Lazy<string> Gxx = new(() => new[] { "g++-16", "g++-15", "g++-14" }.FirstOrDefault(x => (Environment.GetEnvironmentVariable("PATH") ?? "").Split(':').Any(p => File.Exists(Path.Combine(p, x)))) ?? "g++");

    static void Must(Ran r, string what) { if (r.Code != 0) throw new Failed($"compiling {what} failed:\n{r.Text[Math.Max(0, r.Text.Length - 2000)..]}"); }

    /// <summary>Compiles headers once for all models, which saves most of a small model's build time. Returns compiler arguments.</summary>
    string[] CompiledHeader(string name, string text, string[] flags)
    {
        var std = name == "verilator" ? "-std=c++20" : "-std=c++26";
        var state = string.Join("\n", [text, Cxx, std, "C#", .. flags, .. new DirectoryInfo(Runtime).GetFiles("*.h*").OrderBy(f => f.Name, StringComparer.Ordinal).Select(f => $"{f.Name} {f.LastWriteTimeUtc.Ticks} {f.Length}")]);
        var folder = Path.Combine(Work, $"{name}-{Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(state)))[..12]}"); string pch = Path.Combine(folder, "all.pch"), o = Path.Combine(folder, "all.o"), h = Path.Combine(folder, "all.h");
        Once(Path.Combine(folder, "ready"), () =>
        {
            File.WriteAllText(h, text);
            Must(Sh([Cxx, std, "-O0", "-pthread", "-w", .. flags, "-x", "c++-header", "-Xclang", "-fmodules-codegen", "-fpch-instantiate-templates", h, "-o", pch], folder, 600), $"{name} headers");
            Must(Sh([Cxx, "-O0", "-pthread", "-w", "-c", pch, "-o", o], folder, 600), $"{name} headers");
        });
        return ["-include-pch", pch, o];
    }

    /// <summary>Writes s.uhdm for t.sv. Returns null, or a class of failure and its text.</summary>
    public (string Kind, string Text)? Elaborate(string folder)
    {
        string[] front = Vfe.EndsWith(".dll") ? [Dotnet, Vfe] : [Vfe];
        var r = Sh([.. front, "--no-skip-identical", "--single-unit", "--uhdm", "s.uhdm", "--top-module", "t", "t.sv"], folder, 60, false);
        return r.Code == 0 ? null : (r.Code < 0 || r.Crashed || r.Text.Contains("Unhandled") ? "front end crashed" : "front end refused", r.Text);
    }

    public Ran RunModel(string folder, string settle) => Sh(["./model"], folder, RunSeconds, true, ("VELOSIM_SETTLE", settle));

    /// <summary>Builds and runs a model from s.uhdm. Returns "ok" or a class of failure, and the text.</summary>
    public (string Kind, string Text) VeloSim(string folder, string name = "model", Model? model = null, bool outsideClock = false)
    {
        var m = model ?? Base; var sub = Path.Combine(folder, name); Directory.CreateDirectory(sub); File.Delete(Path.Combine(sub, "Vt.h"));   // the generator keeps an existing one
        string[] own = outsideClock ? [] : ["--self-driven"];
        var r = Sh([Reader, "../s.uhdm", "Vt.h", "--settle-reads", "--no-assert-case", .. own, .. m.Options], sub, 60);
        if (r.Code != 0) return (r.Code < 0 || r.Crashed ? "generator crashed" : "generator refused", r.Text);
        string[] defines = outsideClock ? Clocked : [.. Clocked, "-DVS_SELF_DRIVEN=1"], headers = m.Flags[0] != "-O0" ? [] : CompiledHeader("velosim", "#include \"velosim_verilated.hpp\"\n", [$"-I{Runtime}"]);
        r = Sh([name == "gcc" ? Gxx.Value : Cxx, "-std=c++26", .. m.Flags, "-pthread", "-w", "-I.", $"-I{Runtime}", .. headers, .. defines, Path.Combine(Source, "tools/M10Qualification/upstream_host.cpp"), .. Imported(folder), "-fuse-ld=gold", "-o", "model"], sub, 300);
        if (r.Code != 0) return ("bad C++", r.Text);
        r = RunModel(sub, m.Settle);
        return r.Code == 0 ? ("ok", r.Text) : (r.Code == Ran.Late ? "model hangs" : r.Crashed ? "model crashed" : "model failed", r.Text[Math.Max(0, r.Text.Length - 3000)..]);
    }

    /// <summary>Verilator's runtime and headers, compiled once. Returns compiler arguments.</summary>
    string[] VerilatorRuntime()
    {
        Directory.CreateDirectory(Work); var root = Path.Combine(Sh([Verilator, "--getenv", "VERILATOR_ROOT"], Work, 60).Text.Trim(), "include");
        string[] flags = [.. new[] { "COVERAGE", "SC", "TRACE", "TRACE_FST", "TRACE_VCD", "TRACE_SAIF" }.Select(x => $"-DVM_{x}=0"), "-DVM_TIMING=1", $"-I{root}", $"-I{root}/vltstd"];
        var headers = CompiledHeader("verilator", "#include \"verilated.h\"\n#include \"verilated_timing.h\"\n", flags); var folder = Path.GetDirectoryName(headers[1])!;
        string[] parts = ["verilated", "verilated_timing", "verilated_random", "verilated_threads", "verilated_dpi"];
        Once(Path.Combine(folder, "runtime"), () => { foreach (var x in parts) Must(Sh([Cxx, "-std=c++20", "-O0", "-pthread", "-w", .. flags, "-c", $"{root}/{x}.cpp", "-o", $"{x}.o"], folder, 600), "Verilator's runtime"); });
        return [.. flags, .. headers, .. parts.Select(x => Path.Combine(folder, x + ".o"))];
    }

    /// <summary>What a design printed, without warnings and the indented lines that belong to them. A design prints indented lines too, as in $display(0).</summary>
    static string WithoutWarnings(string text, string warning, Func<string, bool> other)
    {
        var within = false; List<string> kept = [];
        foreach (var l in text.Split('\n'))
        {
            within = l.StartsWith(warning) || within && l.StartsWith("         ");
            if (!within && !other(l)) kept.Add(l);
        }
        return string.Join("\n", kept);
    }

    /// <summary>Builds and runs t.sv with Verilator.</summary>
    public (string Kind, string Text) RunVerilator(string folder, params string[] options)
    {
        var sub = Path.Combine(folder, "verilator");
        if (Directory.Exists(sub)) Directory.Delete(sub, true);
        var r = Sh([Verilator, "--cc", "--main", "--exe", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", "--no-assert-case", "--prefix", "Vt", "--top-module", "t", "--Mdir", "verilator",
            "--x-assign", "0", "--x-initial", "0", .. options, "t.sv"], folder, 60);
        if (r.Code != 0) return ("Verilator refused", r.Text);
        var parts = Directory.GetFiles(sub, "*.cpp").Select(Path.GetFileName).Where(n => n != "Vt__ALL.cpp").Order(StringComparer.Ordinal);
        File.WriteAllText(Path.Combine(sub, "all.cpp"), string.Concat(parts.Select(n => $"#include \"{n}\"\n")));
        r = Sh([Cxx, "-std=c++20", "-O0", "-pthread", "-w", "-Wno-c++11-narrowing", .. VerilatorRuntime(), "-I.", "all.cpp", .. Imported(folder), "-fuse-ld=gold", "-o", "model"], sub, 300);
        if (r.Code != 0) return ("Verilator's C++ is bad", r.Text);
        r = Sh(["verilator/model"], folder, RunSeconds);
        // Without its solver, such as z3, randomize() fails and the variables keep values that break every constraint.
        if (r.Text.Contains("Unable to communicate with SAT solver")) return ("Verilator has no constraint solver (install z3)", r.Text);
        if (r.Text.Contains("RULE")) return ("Verilator broke a constraint", r.Text);
        // Verilator 5.050 gets some constant functions wrong, so the lines about them count only for VeloSim. A failed randomize() gives warnings.
        return (r.Code == 0 ? "ok" : "Verilator's model failed", WithoutWarnings(r.Text, "%Warning", l => l.StartsWith("- ") || l.StartsWith("CONST")));
    }

    /// <summary>Builds and runs t.sv with Icarus, which reads only designs of generator --plain and small examples.</summary>
    public (string Kind, string Text) Icarus(string folder)
    {
        if (Imports(folder)) return ("Icarus has no C functions", "");
        var text = AroundFaults(File.ReadAllText(Path.Combine(folder, "t.sv"))); Ran r = default!;
        for (var again = 0; again < 2; again++)
        {
            File.WriteAllText(Path.Combine(folder, "icarus.sv"), text);
            r = Sh(["iverilog", "-g2012", "-s", "t", "-o", "icarus.vvp", "icarus.sv"], folder, 60);
            if (r.Code != 0) return ("Icarus can't read it", r.Text);
            // Icarus calculates what goes to a port with too few bits, and says so. A cast gives it the width of the port (IEEE 1800-2023 23.3.3).
            var lines = text.Split('\n'); var wider = false;
            foreach (Match m in Narrow().Matches(r.Text))
            {
                var port = $".{m.Groups[2].Value}(";
                for (var i = int.Parse(m.Groups[1].Value) - 1; i < lines.Length; i++)
                {
                    var from = lines[i].IndexOf(port, StringComparison.Ordinal); if (from < 0) { if (lines[i].TrimEnd().EndsWith(");") && !lines[i].TrimStart().StartsWith('.')) break; continue; }
                    from += port.Length; var to = Closing(lines[i], from); if (to < 0 || lines[i][from..to].All(c => char.IsLetterOrDigit(c) || c is '_' or '[' or ']' or ':')) break;   // a plain name may be an output
                    lines[i] = $"{lines[i][..from]}{m.Groups[3].Value}'({lines[i][from..to]}){lines[i][to..]}"; wider = true; break;
                }
            }
            if (!wider) break;
            text = string.Join('\n', lines);
        }
        r = Sh(["vvp", "-n", "icarus.vvp"], folder, 60);
        return (r.Code == 0 ? "ok" : "Icarus failed", WithoutWarnings(r.Text, "WARNING:", l => l.StartsWith("CONST") || l.Contains("$finish called at")));
    }

    [GeneratedRegex(@"icarus\.sv:(\d+): warning: Port \d+ \((\w+)\) of \w+ expects (\d+) bits, got \d+\.\n[^\n]*Padding")] private static partial Regex Narrow();
    [GeneratedRegex(@"\[(\w+\[\d+:\d+\])(?=\]| [+-]:)")] private static partial Regex SliceAsIndex();
    [GeneratedRegex(@"^(module|package|interface)\b(?>[^;()]|\((?<open>)|\)(?<-open>))*(?(open)(?!));", RegexOptions.Multiline)] private static partial Regex Unit();
    [GeneratedRegex(@"function automatic (?:logic|bit)( signed)?(?: \[[^\]]*\])? (\w+)\(")] private static partial Regex PackageFunction();
    [GeneratedRegex(@"\bpk::(\w+)\(")] private static partial Regex PackageCall();
    [GeneratedRegex(@"\$(countones|onehot0|onehot|isunknown|clog2)\(")] private static partial Regex Counting();

    /// <summary>Where the bracket closes whose inside begins at from, or -1.</summary>
    static int Closing(string text, int from)
    {
        for (int i = from, open = 1; i < text.Length; i++) if (text[i] == '(') open++; else if (text[i] == ')' && --open == 0) return i;
        return -1;
    }

    /// <summary>
    /// The same design in words that Icarus 12 gets right, so that only new faults of it show up. The README lists the faults. $countones and its
    /// relatives read a wrong value if their argument is calculated, $clog2 of a negative constant takes it as wider than it is, and a slice
    /// of a signed variable as an index counts as signed.
    /// </summary>
    static string AroundFaults(string text)
    {
        var counts = false;
        for (var at = 0; Counting().Match(text, at) is { Success: true } m; at = m.Index + 1)
        {
            int from = m.Index + m.Length, to = Closing(text, from); if (to < 0) break;
            string what = m.Groups[1].Value, x = $"{{{text[from..to]}}}"; counts |= what == "countones";
            if (what == "clog2" && !x.Contains("'s")) continue;
            var other = what switch
            {
                "clog2" => $"$clog2({x})", "countones" => $"icarus_countones({x})", "isunknown" => $"((^{x}) === 1'bx)",
                "onehot0" => $"(~|({x} & ({x} - 1'b1)))", _ => $"((|{x}) & (~|({x} & ({x} - 1'b1))))"
            };
            text = $"{text[..m.Index]}{other}{text[(to + 1)..]}";
        }
        text = SliceAsIndex().Replace(text, "[{$1}");
        // The result of a function of a package, for example logic signed [3:0], keeps its own sign and width next to other values, or turns into x.
        var signed = PackageFunction().Matches(text).GroupBy(m => m.Groups[2].Value).ToDictionary(g => g.Key, g => g.First().Groups[1].Success);
        for (var at = 0; PackageCall().Match(text, at) is { Success: true } m; at = m.Index + m.Length)
        {
            int to = Closing(text, m.Index + m.Length); if (to < 0) break;
            if (!signed.TryGetValue(m.Groups[1].Value, out var sign) || text[..m.Index].EndsWith('{') && text[to..].StartsWith(")}")) continue;
            text = $"{text[..m.Index]}{(sign ? "$signed(" : "")}{{{text[m.Index..(to + 1)]}}}{(sign ? ")" : "")}{text[(to + 1)..]}";
        }
        // Each module and package gets the function, because a constant function may call only functions of its own module. The lines keep their numbers.
        return !counts ? text : Unit().Replace(text, m => m.Value + " function automatic int icarus_countones(input logic [2047:0] a); icarus_countones = 0; "
            + "for (int i = 0; i < 2048; i++) if (a[i] === 1'b1) icarus_countones = icarus_countones + 1; endfunction");
    }

    /// <summary>The lines to compare. Those with RP come from blocks that may run in any order at the same time.</summary>
    static string[] Lines(string text)
    {
        var all = text.Trim().Split('\n').Select(l => l.TrimEnd()).ToList();
        return [.. all.Where(l => !l.Contains("RP")), .. all.Where(l => l.Contains("RP")).Order(StringComparer.Ordinal)];
    }

    /// <summary>Where text a differs from text b first, or "" if it doesn't.</summary>
    public static string FirstDifference(string a, string b)
    {
        string[] x = Lines(a), y = Lines(b);
        for (var i = 0; i < Math.Min(x.Length, y.Length); i++)
        {
            if (x[i] == y[i]) continue;
            string[] p = x[i].Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries), q = y[i].Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
            var fields = Enumerable.Range(0, Math.Min(p.Length, q.Length)).Where(k => p[k] != q[k]).ToList(); var shown = string.Join("; ", fields.Take(2).Select(k => $"{p[k]} for {q[k]}"));
            var atOnce = p is ["RP", "SIG", _, var t, ..] && x.First(l => l.StartsWith("RP SIG")).Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries)[3] == t ? " at the first clock" : "";   // see Shrinker.Classify
            return $"line {i}{atOnce} fields [{string.Join(", ", fields.Take(8))}]: {shown[..Math.Min(200, shown.Length)]}";
        }
        return x.Length != y.Length ? $"{x.Length} lines for {y.Length}" : "";
    }

    [GeneratedRegex("rror|UNSUPP|unres|line|signal")] private static partial Regex Telling();
    public static string Brief(string text)
    {
        var all = text.TrimEnd('\n').Split('\n'); var some = all.Where(l => Telling().IsMatch(l) && !l.Contains("classes=")).Take(2).ToArray();
        var s = string.Join(" / ", some.Length > 0 ? some : all.TakeLast(2)); return s[..Math.Min(230, s.Length)];
    }

    /// <summary>Compares VeloSim's usual model for the design t.sv in this folder with each partner.</summary>
    public List<Found> Compare(string folder, params string[] partners)
    {
        var four = partners.Contains("four");
        if (Elaborate(folder) is { } failed) return [new("velosim", failed.Kind, failed.Text)];
        var firstLine = File.ReadLines(Path.Combine(folder, "t.sv")).FirstOrDefault() ?? "";
        // A two-state run would erase the very X values being counted.
        bool driverFour = firstLine.StartsWith(DriverChecks.Four, StringComparison.Ordinal);
        var (kind, usual) = VeloSim(folder, model: driverFour ? Models["four"] : null, outsideClock: four || driverFour);
        if (kind != "ok") return [new("velosim", kind, usual)];
        // The generator supplied the expected literals. A matching failure
        // from another simulator cannot vindicate a wrong table read.
        if (DriverChecks.IsDesign(firstLine) && usual.Trim() != firstLine["// expected ".Length..])
            return [new("velosim", "driver check failed", firstLine + "\n" + usual)];
        if (firstLine?.StartsWith(SystemChecks.Prefix, StringComparison.Ordinal) == true && usual.Trim() != firstLine["// expected ".Length..])
            return [new("velosim", "system check failed", firstLine + "\n" + usual)];
        if (firstLine?.StartsWith(NameChecks.Prefix, StringComparison.Ordinal) == true && usual.Trim() != firstLine["// expected ".Length..])
            return [new("velosim", "name check failed", firstLine + "\n" + usual)];
        if (usual.Contains(LookupChecks.Failure))
            return [new("velosim", "lookup failed", usual.Split('\n').First(l => l.Contains(LookupChecks.Failure)))];
        if (!usual.Contains("LOOKUPS_DONE") && firstLine?.StartsWith("// lookup checks,") == true)
            return [new("velosim", "lookup failed", "missing LOOKUPS_DONE")];
        List<Found> found = [];
        // A model times two versions of its settled logic while it runs. Both must agree.
        var plain = RunModel(Path.Combine(folder, "model"), "plain");
        if (plain.Code != 0 || FirstDifference(plain.Text, usual) != "") found.Add(new("plain", "DIFFERENT", FirstDifference(plain.Text, usual)));
        if (driverFour) return found.Count == 0 ? [new("four", "same", usual)] : found;
        // The design checks its own constraints.
        if (usual.Split('\n').FirstOrDefault(l => l.Contains("RULE")) is { } broken
            && (Hardware.Is(folder) || Verilator == "" || RunVerilator(folder, "-O0").Kind != "Verilator broke a constraint")) found.Add(new("velosim", "broke a constraint", broken));   // if both do, the rule is wrong, for example because the shrinker cut into it. Hardware was made with its right answers
        foreach (var partner in partners)
        {
            string text, detail = "";
            if (partner == "arcilator")
            {
                (kind, text, var left) = Arcilator(folder);
                found.Add(kind != "ok" ? new(partner, kind, text) : text != "" ? new(partner, "DIFFERENT", text) : new(partner, left.Count > 0 ? "same, without some modules" : "same", string.Join("; ", left)));
                continue;
            }
            if (Others.Contains(partner))
            {
                (kind, text) = partner == "icarus" ? Icarus(folder) : RunVerilator(folder, partner == "verilator-O0" ? ["-O0"] : []);
                if (kind == "ok") detail = FirstDifference(usual, text);
            }
            else
            {
                (kind, text) = VeloSim(folder, partner, Models[partner], four);
                if (kind == "ok") detail = FirstDifference(text, usual);
                if (partner == "share" && kind == "ok" && detail == "") detail = FirstDifference(RunModel(Path.Combine(folder, partner), "plain").Text, usual);   // its other version reads wires in another way
            }
            found.Add(detail != "" ? new(partner, "DIFFERENT", detail) : new(partner, kind == "ok" ? "same" : kind, text));
        }
        return found;
    }
}

/// <summary>An error whose text is for the user.</summary>
public sealed class Failed(string text) : Exception(text);
