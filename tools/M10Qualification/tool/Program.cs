using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Qualification;

internal static class Program
{
    internal static readonly JsonSerializerOptions Json = new() { PropertyNameCaseInsensitive = true, WriteIndented = false };

    public static async Task<int> Main(string[] args)
    {
        try
        {
            switch (args.FirstOrDefault())
            {
                case "lowering" when args.Length == 5:
                    return await Lowering.Run(args[1],args[2],args[3],args[4]);
                case "shrink" when args.Length == 10:
                    return await Shrink.Run(args);
                case "screen" when args.Length == 9:
                    return await Upstream.Screen(args[1], args[2], args[3], args[4], args[5], args[6], args[7], int.Parse(args[8]));
                case "screen-summary" when args.Length == 4:
                    return Upstream.Summarize(args[1], args[2], args[3]);
                case "run" when args.Length is >= 5 and <= 7:
                    return await Runner.Run(args[1], args[2], args[3], args[4], args.Length > 5 ? int.Parse(args[5]) : 0, args.Length > 6 ? int.Parse(args[6]) : int.MaxValue);
                case "check" when args.Length == 4: return Evidence.Check(args[1], args[2], args[3]);
                case "import" when args.Length == 6: return Importer.Import(args[1], args[2], args[3], args[4], args[5]);
                default:
                    Console.Error.WriteLine("lowering drivers.jsonl staged-test_regress compiler NEW-output");
                    Console.Error.WriteLine("shrink input.sv NEW-root target-cc control-cc 2state|4state stop-line witness budget seed");
                    Console.Error.WriteLine("screen-summary release-tree raw-batch NEW-summary.csv (use @all in the screen plan slot)");
                    Console.Error.WriteLine("run manifest.json velosim_cc cxx NEW-output-root [start count]\ncheck manifest.json results.jsonl raw-root\nimport suite eligible.txt statuses.tsv scripts-root NEW-output-root\nscreen treeA treeB plan.md host.cpp velosim_cc cxx NEW-output-root jobs");
                    return 2;
            }
        }
        catch (Exception e) when (e is IOException or KeyNotFoundException or InvalidDataException or TimeoutException or ArgumentException or JsonException or FormatException or InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            Console.Error.WriteLine($"qualification infrastructure error: {e.Message}");
            return 2;
        }
    }
}

internal sealed record Probe(string Id, string File, string Mode, Contract Expected, string Issue, bool Reference = true, string[]? Flags = null, string SourceHash = "", string DriverHash = "", string Timescale = "1ns/1ps", string? ReferenceStdout = null);
internal sealed record ReferenceEvidence(Phase Compile, Phase? Run);
internal sealed record Phase(string Name, string[] Command, double DurationMs, int ExitCode, bool Timeout, string Stdout, string Stderr, string StdoutHash, string StderrHash,
    long? SampledPeakWorkingSetBytes = null);
internal sealed record Attempt(string Id, string Variant, string RunId, string InputHash, string CompilerHash, string CxxHash, string ToolHash,
    string Mode, int Seed, string Top, string Timescale, string[] Defines, string[] Includes, Phase[] Phases,
    string Artifact, string ArtifactHash, Contract Expected, Observation Observed, string OriginalStatus, string Verdict, string Confidence, string[] Issues,
    string DriverHash = "", string ManifestHash = "", Dictionary<string, string>? GeneratedHashes = null, string? ReferenceHash = null);
internal sealed record Inventory(string CompilerHash, string CxxHash, string ToolHash, string ManifestHash);

internal static class Files
{
    internal static string Hash(string path)
    {
        using var file = File.OpenRead(path);
        return Convert.ToHexStringLower(SHA256.HashData(file));
    }
    internal static string Contained(string root, string relative)
    {
        var full = Path.GetFullPath(relative, root);
        if (Path.IsPathRooted(relative) || !full.StartsWith(Path.GetFullPath(root) + Path.DirectorySeparatorChar, StringComparison.Ordinal))
            throw new InvalidDataException("Evidence path escapes root");
        return full;
    }
    internal static void NewRoot(string path)
    {
        if (!Directory.Exists(Path.GetDirectoryName(Path.GetFullPath(path)))) throw new DirectoryNotFoundException("Parent missing");
        if (Directory.Exists(path) || File.Exists(path)) throw new InvalidDataException("Output root must be new; preserve previous attempts");
        Directory.CreateDirectory(path);
    }
    internal static Probe[] Probes(string manifest)
    {
        var probes = JsonSerializer.Deserialize<Probe[]>(File.ReadAllText(manifest), Program.Json) ?? throw new InvalidDataException("Empty manifest");
        Checker.ValidateIds(probes.Select(p => p.Id).ToArray(), probes.Select(p => p.Id).ToArray());
        foreach (var p in probes)
            if (!Regex.IsMatch(p.Id, "^[a-zA-Z0-9_-]+$") || p.Mode is not ("2state" or "4state")) throw new InvalidDataException("Invalid ID/mode");
        return probes;
    }
}

internal static class Processes
{
    // The largest limit VeloSim's own ProcessRunner accepts.
    internal const int MaxCharactersPerStream = 64 * 1024 * 1024;

    // Null means the stream passed the limit.
    private static async Task<StringBuilder?> ReadBounded(StreamReader reader, int maximum, CancellationTokenSource stop, CancellationToken cancellationToken)
    {
        var text = new StringBuilder();
        var buffer = new char[4096];
        int count;
        while ((count = await reader.ReadAsync(buffer, cancellationToken)) != 0)
        {
            if (count > maximum - text.Length) { stop.Cancel(); return null; }
            text.Append(buffer, 0, count);
        }
        return text;
    }

    // Await redirected streams concurrently to avoid deadlocks. Only this child tree can be killed.
    // A child that prints without end is stopped like one that runs without end: every
    // caller already refuses a phase marked Timeout. The transcript names the real cause.
    internal static async Task<Phase> Run(string name, string executable, IEnumerable<string> arguments, string cwd, int seconds = 60, string? transcriptDirectory = null,
        int maxCharactersPerStream = MaxCharactersPerStream)
    {
        if (!Directory.Exists(cwd)) throw new DirectoryNotFoundException(cwd);
        var args = arguments.ToArray();
        var info = new ProcessStartInfo(executable) { WorkingDirectory = cwd, UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (var arg in args) info.ArgumentList.Add(arg);
        var sw = Stopwatch.StartNew();
        using var process = Process.Start(info) ?? throw new InvalidOperationException("Process not started");
        using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(seconds));
        using var drain = new CancellationTokenSource();
        var stdout = ReadBounded(process.StandardOutput, maxCharactersPerStream, deadline, drain.Token);
        var stderr = ReadBounded(process.StandardError, maxCharactersPerStream, deadline, drain.Token);
        bool timeout = false;
        long? peak = null;
        try
        {
            // A child can inherit a pipe from a parent that exits early. The
            // deadline must include EOF on both streams as well as parent exit.
            var completed = Task.WhenAll(process.WaitForExitAsync(), stdout, stderr);
            using var timer = new PeriodicTimer(TimeSpan.FromMilliseconds(100));
            while (!completed.IsCompleted)
            {
                var tick = timer.WaitForNextTickAsync(deadline.Token).AsTask();
                if (await Task.WhenAny(completed, tick) == completed) break;
                await tick;
                try
                {
                    process.Refresh();
                    var bytes = process.PeakWorkingSet64;
                    if (bytes > 0) peak = Math.Max(peak ?? 0, bytes);
                }
                catch (InvalidOperationException) { /* Exited between samples. */ }
                catch (System.ComponentModel.Win32Exception) { /* OS counter unavailable. */ }
            }
            await completed;
            if (await stdout is null || await stderr is null) throw new OperationCanceledException();
        }
        catch (OperationCanceledException)
        {
            timeout = true;
            try { if (!process.HasExited) process.Kill(entireProcessTree: true); }
            catch (InvalidOperationException) when (process.HasExited) { }
            await process.WaitForExitAsync().WaitAsync(TimeSpan.FromSeconds(5));
            drain.CancelAfter(TimeSpan.FromSeconds(2));
        }
        var op = name + ".stdout";
        var ep = name + ".stderr";
        // A cancelled stream cannot supply a complete transcript. Never accept
        // a partial record as a successful run.
        async Task Transcript(Task<StringBuilder?> stream, string path)
        {
            StringBuilder text;
            try { text = await stream.WaitAsync(drain.Token) ?? new("OUTPUT_LIMIT_EXCEEDED\n"); }
            catch (OperationCanceledException) when (timeout) { text = new("INCOMPLETE_PIPE_CAPTURE\n"); }
            await using var file = new StreamWriter(path);
            foreach (var chunk in text.GetChunks()) await file.WriteAsync(chunk);
        }
        cwd = transcriptDirectory ?? cwd;
        await Transcript(stdout, Path.Combine(cwd, op));
        await Transcript(stderr, Path.Combine(cwd, ep));
        return new(name, [executable, .. args], sw.Elapsed.TotalMilliseconds, process.ExitCode, timeout, op, ep,
            Files.Hash(Path.Combine(cwd, op)), Files.Hash(Path.Combine(cwd, ep)), peak);
    }
}

internal static class Runner
{
    internal static async Task<int> Run(string manifestPath, string compiler, string cxx, string output, int start, int count)
    {
        manifestPath = Path.GetFullPath(manifestPath);
        compiler = Path.GetFullPath(compiler); cxx = Path.GetFullPath(cxx); output = Path.GetFullPath(output);
        if (start < 0 || count < 1) throw new ArgumentException("Invalid batch range");
        var probes = Files.Probes(manifestPath);
        var root = Path.GetDirectoryName(manifestPath)!;
        Files.NewRoot(output);
        File.Copy(manifestPath, Path.Combine(output, "manifest.json"));
        string compilerHash = Files.Hash(compiler), cxxHash = Files.Hash(cxx), toolHash = Files.Hash(typeof(Program).Assembly.Location);
        var selected = probes.Skip(start).Take(count).Select(p => p with {
            SourceHash = Files.Hash(Files.Contained(root, p.File)), DriverHash = Files.Hash(Path.Combine(root, "driver.cpp")) }).ToArray();
        File.WriteAllText(Path.Combine(output, "selected.json"), JsonSerializer.Serialize(selected, Program.Json));
        var manifestHash = Files.Hash(Path.Combine(output, "selected.json"));
        File.WriteAllText(Path.Combine(output, "inventory.json"), JsonSerializer.Serialize(new Inventory(compilerHash, cxxHash, toolHash, manifestHash), Program.Json));
        using var records = new StreamWriter(Path.Combine(output, "results.jsonl"));
        int failed = 0;
        foreach (var p in selected)
        {
            var dir = Path.Combine(output, p.Id);
            Directory.CreateDirectory(dir);
            var source = Files.Contained(root, p.File);
            File.Copy(source, Path.Combine(dir, "input.sv"));
            File.Copy(Path.Combine(root, "driver.cpp"), Path.Combine(dir, "driver.cpp"));
            var inputHash = Files.Hash(Path.Combine(dir, "input.sv"));
            List<Phase> phases = [];
            var gen = await Processes.Run("generate", compiler, ["--cc", "--top", "top", "--threads", "1", "--Mdir", "gen", .. (p.Mode == "4state" ? new[] { "--4state" } : []), .. (p.Flags ?? []), "input.sv"], dir);
            phases.Add(gen);
            bool buildOk = gen.ExitCode == 0 && !gen.Timeout && File.Exists(Path.Combine(dir, "gen/Vtop.h"));
            if (buildOk)
            {
                // Compile and link are separate: neither phase can reuse an artifact from another attempt.
                var cp = await Processes.Run("compile", cxx, ["-std=c++20", "-O3", "-fvectorize", "-fslp-vectorize", "-pthread", "-Igen", "-c", "driver.cpp", "-o", "model.o"], dir);
                phases.Add(cp); buildOk = cp.ExitCode == 0 && !cp.Timeout && File.Exists(Path.Combine(dir, "model.o"));
            }
            if (buildOk)
            {
                var link = await Processes.Run("link", cxx, ["-pthread", "model.o", "-o", "model"], dir);
                phases.Add(link); buildOk = link.ExitCode == 0 && !link.Timeout && File.Exists(Path.Combine(dir, "model"));
            }
            Phase? run = null;
            if (buildOk) { run = await Processes.Run("execute", Path.Combine(dir, "model"), [], dir, 5); phases.Add(run); }
            var terminal = run ?? phases.Last();
            var observed = new Observation(terminal.ExitCode, phases.Any(x => x.Timeout), buildOk, buildOk,
                File.ReadAllText(Path.Combine(dir, terminal.Stdout)), File.ReadAllText(Path.Combine(dir, terminal.Stderr)));
            var artifactHash = buildOk ? Files.Hash(Path.Combine(dir, "model")) : "";
            var record = new Attempt(p.Id, p.Mode, Path.GetFileName(output), inputHash, compilerHash, cxxHash, toolHash, p.Mode, 0,
                "top", p.Timescale, [], [], phases.ToArray(), p.Id + "/model", artifactHash, p.Expected, observed,
                "unavailable", Evidence.Verdict(p.Expected, observed), "direct-observation", p.Issue.Length == 0 ? [] : [p.Issue],
                p.DriverHash, manifestHash, Directory.Exists(Path.Combine(dir, "gen")) ? Directory.EnumerateFiles(Path.Combine(dir, "gen"))
                    .ToDictionary(f => "gen/" + Path.GetFileName(f), Files.Hash, StringComparer.Ordinal) : []);
            if (p.Reference && !OperatingSystem.IsWindows())
            {
                var referenceCompile = await Processes.Run("reference-compile", "/usr/bin/iverilog", ["-g2012", "-s", "top", "-o", "reference.vvp", "input.sv"], dir);
                Phase? referenceRun = null;
                if (referenceCompile.ExitCode == 0 && !referenceCompile.Timeout)
                    referenceRun = await Processes.Run("reference-run", "/usr/bin/vvp", ["-N", "reference.vvp"], dir, 5);
                var path = Path.Combine(dir, "reference.json");
                await File.WriteAllTextAsync(path, JsonSerializer.Serialize(new ReferenceEvidence(referenceCompile, referenceRun), Program.Json));
                record = record with { ReferenceHash = Files.Hash(path) };
            }
            record = record with { Verdict = Evidence.CheckedVerdict(p, observed, dir, record.ReferenceHash) };
            if (record.Verdict is not ("confirmed-pass" or "expected-negative")) failed++;
            await records.WriteLineAsync(JsonSerializer.Serialize(record, Program.Json));
            await records.FlushAsync();
            Console.WriteLine($"{p.Id}: {record.Verdict}");
        }
        Evidence.Check(Path.Combine(output, "selected.json"), Path.Combine(output, "results.jsonl"), output);
        Console.WriteLine($"{selected.Length} probes; {failed} contract failures");
        // Semantic failures are findings, not a failed runner. The machine-readable verdict preserves them.
        return 0;
    }
}

internal static class Evidence
{
    // Only probes with a pinned reference transcript require agreement.
    // Other probes can intentionally observe host ports or mode differences.
    internal static string CheckedVerdict(Probe probe, Observation observed, string dir, string? hash)
    {
        var primary = Verdict(probe.Expected, observed);
        if (probe.ReferenceStdout is null) return primary;
        if (!probe.Reference) throw new InvalidDataException("Required reference disabled");
        if (hash is null) return "reference-unavailable";
        var path = Path.Combine(dir, "reference.json");
        if (Files.Hash(path) != hash) throw new InvalidDataException("Reference evidence changed");
        var evidence = JsonSerializer.Deserialize<ReferenceEvidence>(File.ReadAllText(path), Program.Json)
            ?? throw new InvalidDataException("Empty reference record");
        void Verify(Phase phase, string name, string[] command)
        {
            if (phase.Name != name || !command.SequenceEqual(phase.Command) ||
                phase.Stdout != name + ".stdout" || phase.Stderr != name + ".stderr" ||
                Files.Hash(Path.Combine(dir, phase.Stdout)) != phase.StdoutHash ||
                Files.Hash(Path.Combine(dir, phase.Stderr)) != phase.StderrHash)
                throw new InvalidDataException("Invalid reference phase or output");
        }
        Verify(evidence.Compile, "reference-compile", ["/usr/bin/iverilog", "-g2012", "-s", "top", "-o", "reference.vvp", "input.sv"]);
        if (evidence.Compile.Timeout || evidence.Compile.ExitCode != 0 || evidence.Run is not { } run)
            return "reference-unavailable";
        Verify(run, "reference-run", ["/usr/bin/vvp", "-N", "reference.vvp"]);
        if (run.Timeout || run.ExitCode != 0) return "reference-unavailable";
        if (File.ReadAllText(Path.Combine(dir, run.Stdout)) != probe.ReferenceStdout ||
            File.ReadAllText(Path.Combine(dir, run.Stderr)).Length != 0 ||
            File.ReadAllText(Path.Combine(dir, evidence.Compile.Stderr)).Length != 0)
            return "reference-disagreement";
        return primary;
    }

    internal static string Verdict(Contract contract, Observation observed) => Checker.Accept(contract, observed)
        ? (contract.Kind != "positive" ? "expected-negative" : "confirmed-pass")
        : (observed.Timeout ? "infrastructure-failure" : "confirmed-other-failure");

    internal static int Check(string manifestPath, string resultsPath, string rawRoot)
    {
        rawRoot = Path.GetFullPath(rawRoot);
        var probes = Files.Probes(manifestPath).ToDictionary(p => p.Id, StringComparer.Ordinal);
        var inventory = JsonSerializer.Deserialize<Inventory>(File.ReadAllText(Path.Combine(rawRoot, "inventory.json")), Program.Json)
            ?? throw new InvalidDataException("Missing tool inventory");
        if (inventory.ManifestHash != Files.Hash(manifestPath)) throw new InvalidDataException("Manifest hash mismatch");
        var attempts = File.ReadLines(resultsPath).Select(l => JsonSerializer.Deserialize<Attempt>(l, Program.Json) ?? throw new InvalidDataException("Null record")).ToArray();
        Checker.ValidateIds(probes.Keys.ToArray(), attempts.Select(a => a.Id).ToArray());
        foreach (var a in attempts)
        {
            var p = probes[a.Id];
            if (a.Timescale != p.Timescale || a.Seed != 0 || a.Top != "top" || a.Variant != p.Mode)
                throw new InvalidDataException("Replay metadata contradicts the selected probe");
            var dir = Files.Contained(rawRoot, a.Id);
            var sourceHash = p.SourceHash.Length == 0 ? Files.Hash(Files.Contained(Path.GetDirectoryName(Path.GetFullPath(manifestPath))!, p.File)) : p.SourceHash;
            if (a.Expected != p.Expected || a.Mode != p.Mode || a.InputHash != sourceHash || a.InputHash != Files.Hash(Path.Combine(dir, "input.sv"))) throw new InvalidDataException("Contract/input mismatch");
            if (a.CompilerHash != inventory.CompilerHash || a.CxxHash != inventory.CxxHash || a.ToolHash != inventory.ToolHash || a.ManifestHash != inventory.ManifestHash)
                throw new InvalidDataException("Tool identity mismatch");
            if (a.DriverHash != Files.Hash(Path.Combine(dir, "driver.cpp")) || a.DriverHash != p.DriverHash) throw new InvalidDataException("Driver hash mismatch");
            if (a.GeneratedHashes is null) throw new InvalidDataException("Generated header inventory missing");
            var generatedDir = Path.Combine(dir, "gen");
            var generatedFiles = Directory.Exists(generatedDir) ? Directory.EnumerateFiles(generatedDir).Select(f => "gen/" + Path.GetFileName(f)).ToArray() : [];
            if (!generatedFiles.ToHashSet(StringComparer.Ordinal).SetEquals(a.GeneratedHashes.Keys) ||
                (a.Observed.CompileSucceeded && !a.GeneratedHashes.ContainsKey("gen/Vtop.h"))) throw new InvalidDataException("Generated inventory incomplete");
            foreach (var (file, hash) in a.GeneratedHashes)
                if (Files.Hash(Files.Contained(dir, file)) != hash) throw new InvalidDataException("Generated header hash mismatch");
            foreach (var phase in a.Phases)
                if (phase.Stdout != phase.Name + ".stdout" || phase.Stderr != phase.Name + ".stderr" ||
                    Files.Hash(Files.Contained(dir, phase.Stdout)) != phase.StdoutHash || Files.Hash(Files.Contained(dir, phase.Stderr)) != phase.StderrHash)
                    throw new InvalidDataException("Log hash mismatch");
            var run = a.Phases.SingleOrDefault(x => x.Name == "execute");
            string[] order = ["generate", "compile", "link", "execute"];
            if (a.Phases.Length is < 1 or > 4 || !a.Phases.Select(x => x.Name).SequenceEqual(order.Take(a.Phases.Length)) ||
                a.Phases.SkipLast(1).Any(x => x.ExitCode != 0 || x.Timeout)) throw new InvalidDataException("Invalid phase sequence");
            var expectedCommands = new Dictionary<string, string[]>(StringComparer.Ordinal) {
                ["generate"] = ["--cc", "--top", "top", "--threads", "1", "--Mdir", "gen", .. (p.Mode == "4state" ? new[] { "--4state" } : []), .. (p.Flags ?? []), "input.sv"],
                ["compile"] = ["-std=c++20", "-O3", "-fvectorize", "-fslp-vectorize", "-pthread", "-Igen", "-c", "driver.cpp", "-o", "model.o"],
                ["link"] = ["-pthread", "model.o", "-o", "model"],
                ["execute"] = []
            };
            foreach (var phase in a.Phases)
            {
                if (phase.Command.Length == 0 || !phase.Command.Skip(1).SequenceEqual(expectedCommands[phase.Name])) throw new InvalidDataException("Command policy mismatch");
                if (phase.Name == "execute")
                {
                    if (phase.Command[0] != Path.Combine(dir, "model")) throw new InvalidDataException("Wrong execution artifact");
                }
                else if (Files.Hash(phase.Command[0]) != (phase.Name == "generate" ? inventory.CompilerHash : inventory.CxxHash))
                    throw new InvalidDataException("Command executable hash mismatch");
            }
            bool built = a.Phases.Length == 4 && a.Phases.Take(3).All(x => x.ExitCode == 0 && !x.Timeout);
            // Bind the digest to the executable named by the command. A valid
            // digest for another file says nothing about this simulation.
            if (a.Artifact != a.Id + "/model") throw new InvalidDataException("Wrong artifact path");
            bool artifact = a.ArtifactHash.Length != 0 && Files.Hash(Path.Combine(dir, "model")) == a.ArtifactHash;
            if (built != artifact || (!built && a.ArtifactHash.Length != 0))
                throw new InvalidDataException("Build and artifact evidence disagree");
            var terminal = run ?? a.Phases.Last();
            if (p.Expected.Kind == "compile-negative" && a.Phases.Length != 1) throw new InvalidDataException("Expected compiler rejection reached a later phase");
            var observed = new Observation(terminal.ExitCode, a.Phases.Any(x => x.Timeout), artifact, built,
                File.ReadAllText(Files.Contained(dir, terminal.Stdout)), File.ReadAllText(Files.Contained(dir, terminal.Stderr)));
            if (observed != a.Observed) throw new InvalidDataException("Observation contradicts process evidence");
            if (a.Verdict != CheckedVerdict(p, observed, dir, a.ReferenceHash)) throw new InvalidDataException("Verdict contradicts oracle");
        }
        File.WriteAllLines(Path.Combine(rawRoot, "summary.csv"), new[] { "id,variant,reported,audited,issue" }.Concat(attempts.OrderBy(a => a.Id, StringComparer.Ordinal).Select(a => $"{a.Id},{a.Variant},{a.OriginalStatus},{a.Verdict},{string.Join(';', a.Issues)}")));
        File.WriteAllLines(Path.Combine(rawRoot, "cross-tab.csv"), new[] { "reported,audited,count" }.Concat(attempts.GroupBy(a => (a.OriginalStatus, a.Verdict)).OrderBy(g => g.Key.Verdict, StringComparer.Ordinal).Select(g => $"{g.Key.OriginalStatus},{g.Key.Verdict},{g.Count()}")));
        return 0;
    }
}

internal static class Importer
{
    // Import only stable regular files. No original script is executed or modified.
    internal static int Import(string suite, string eligible, string statuses, string scripts, string output)
    {
        if (!Directory.Exists(suite) || !Directory.Exists(scripts)) throw new DirectoryNotFoundException("Explicit input directories required");
        var ids = File.ReadAllLines(eligible).Where(x => !string.IsNullOrWhiteSpace(x)).Select(x => x.Trim()).ToArray();
        var rows = File.ReadAllLines(statuses).Where(x => !string.IsNullOrWhiteSpace(x)).Select(x => x.Split('\t')).ToArray();
        if (rows.Any(x => x.Length != 2 || !Regex.IsMatch(x[1], "^[A-Z_]+$"))) throw new InvalidDataException("Statuses must be exact ID<TAB>STATUS with no header");
        Checker.ValidateIds(ids, rows.Select(x => x[0]).ToArray());
        if (ids.Length != 1112) throw new InvalidDataException("Original denominator must be 1112; substitutes require a separate workflow");
        foreach (var id in ids)
            if (!Regex.IsMatch(id, "^t_[A-Za-z0-9_]+$") || !File.Exists(Path.Combine(suite, "test_regress", "t", id + ".pl")))
                throw new InvalidDataException("Missing upstream oracle or unsafe test ID: " + id);
        foreach (var script in new[] { "run-all.ps1", "run-one.ps1", "classify.ps1" })
            if (!File.Exists(Path.Combine(scripts, script))) throw new FileNotFoundException(script);
        Files.NewRoot(output);
        var paths = new[] { eligible, statuses }.Concat(Directory.EnumerateFiles(Path.Combine(suite, "test_regress"), "*", SearchOption.AllDirectories))
            .Concat(new[] { "run-all.ps1", "run-one.ps1", "classify.ps1" }.Select(n => Path.Combine(scripts, n))).ToArray();
        List<object> hashes = [];
        int index = 0;
        foreach (var path in paths)
        {
            if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0) throw new InvalidDataException("Symlink/reparse input rejected");
            var before = Files.Hash(path);
            var dest = Path.Combine(output, $"{index++:D6}-{Path.GetFileName(path)}");
            File.Copy(path, dest);
            if (before != Files.Hash(path) || before != Files.Hash(dest)) throw new InvalidDataException("Changing input; discard incomplete snapshot");
            // Relative logical source name preserves privacy, while exact suite commit is supplied separately.
            hashes.Add(new { source = Path.GetRelativePath(suite, path).Replace('\\', '/'), snapshot = Path.GetFileName(dest), sha256 = before });
        }
        File.WriteAllText(Path.Combine(output, "inventory.json"), JsonSerializer.Serialize(new { denominator = ids.Length, records = hashes }, Program.Json));
        return 0;
    }
}
