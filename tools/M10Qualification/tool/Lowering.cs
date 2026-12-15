using System.Text.Json;

namespace Qualification;

/// <summary>Join observed syntax and UHDM shapes to the original driver verdict.
/// A replay never substitutes for a driver run or changes its qualification.</summary>
internal static class Lowering
{
    internal static SortedDictionary<string,int> Read(string transcript)
    {
        const string prefix = "VSIM_LOWERING ";
        var features = new SortedDictionary<string,int>(StringComparer.Ordinal);
        foreach (var line in transcript.Split('\n').Where(x => x.StartsWith(prefix, StringComparison.Ordinal)))
        {
            using var doc = JsonDocument.Parse(line[prefix.Length..]);
            var stage = doc.RootElement.GetProperty("stage").GetString();
            if (stage is not ("parse" or "parse-error" or "uhdm") ||
                !features.TryAdd(stage, 1) || (stage == "uhdm" && !features.ContainsKey("parse")))
                throw new InvalidDataException("Invalid lowering stage");
            foreach (var item in doc.RootElement.GetProperty("counts").EnumerateObject())
            {
                if (!item.Value.TryGetInt32(out int count) || count < 1 ||
                    !features.TryAdd(stage + "." + item.Name, count))
                    throw new InvalidDataException("Invalid feature count");
            }
        }
        if (features.ContainsKey("parse-error") && features.ContainsKey("parse"))
            throw new InvalidDataException("Conflicting parse results");
        return features;
    }

    // Only the versioned Python adapter's generation phase is replayable.
    // No native compilation, executable or command supplied by the ledger runs.
    internal static string[] Arguments(string[] argv, string output)
    {
        string[] expected = ["./velosim_cc","--cc","--verilator-compat","--threads","1","--prefix","Vt","--Mdir"];
        if (argv.Length < 12 || !argv.Take(8).SequenceEqual(expected) ||
            argv[9] != "-f" || argv[10] != "input.vc" ||
            argv.Skip(11).Any(a => a.StartsWith('-') && a is not
                ("--timing" or "--no-timing" or "--timescale" or "-v" or "-fno-inline")))
            throw new InvalidDataException("Unexpected generation arguments");
        return [.. expected.Skip(1), output, "--print-lowering", .. argv.Skip(9)];
    }

    // Driver-level intersections are leads for review. No claim that an
    // individual syntax node corresponds to a particular opaque block.
    internal static IEnumerable<string> Groups(IReadOnlyDictionary<string,int> features)
    {
        foreach (var key in features.Keys)
        {
            yield return key;
            if (!key.StartsWith("parse.",StringComparison.Ordinal) ||
                !(key.EndsWith("Constraint",StringComparison.Ordinal) ||
                  key.EndsWith("LoopStatement",StringComparison.Ordinal))) continue;
            var state = features.ContainsKey("incomplete") ? "incomplete" :
                !features.ContainsKey("uhdm") ? "no-graph" :
                features.ContainsKey("uhdm.constraint.opaque") ? "opaque-present" : "graph";
            yield return $"joint.{key[6..]}.{state}";
        }
    }

    internal static async Task<int> Run(string ledger, string suite, string compiler, string output)
    {
        suite = Path.GetFullPath(suite);
        compiler = Path.GetFullPath(compiler);
        output = Path.GetFullPath(output);
        if (!Directory.Exists(suite) || !File.Exists(Path.Combine(suite,"input.vc")))
            throw new DirectoryNotFoundException("Expected staged test_regress");
        Files.NewRoot(output);
        var ids = new HashSet<string>(StringComparer.Ordinal);
        var bins = new SortedDictionary<string,List<(string Id,string Kind)>>(StringComparer.Ordinal);
        using var writer = new StreamWriter(Path.Combine(output,"profiles.jsonl"));
        foreach (var line in File.ReadLines(ledger))
        {
            using var doc = JsonDocument.Parse(line);
            var row = doc.RootElement;
            var id = row.GetProperty("id").GetString() ?? "";
            if (id.IndexOfAny(['/', '\\']) >= 0) throw new InvalidDataException("Invalid driver ID");
            var kind = row.GetProperty("kind").GetString() ?? "";
            if (id.Length == 0 || !ids.Add(id) ||
                Files.Hash(Files.Contained(suite,Path.Combine("t",id+".py"))) != row.GetProperty("driver_sha256").GetString())
                throw new InvalidDataException("Missing, duplicate or changed driver " + id);
            var features = new SortedDictionary<string,int>(StringComparer.Ordinal);
            var replays = new List<Phase>();
            foreach (var ev in row.GetProperty("events").EnumerateArray())
            {
                if (ev.GetProperty("phase").GetString()!="generate") continue;
                var dir = Path.Combine(output,$"p{ids.Count}-{replays.Count}");
                Files.NewRoot(dir);
                var args = Arguments(ev.GetProperty("argv").Deserialize<string[]>() ??
                    throw new InvalidDataException("Missing generation arguments"),dir);
                var result = await Processes.Run("observe",compiler,args,suite,300,dir);
                replays.Add(result);
                if (result.ExitCode != ev.GetProperty("status").GetInt32())
                    features["generation-status-change"]=1;
                var counts = result.Timeout ? new SortedDictionary<string,int>(StringComparer.Ordinal) :
                    Read(await File.ReadAllTextAsync(Path.Combine(dir,result.Stderr)));
                if (result.Timeout || result.ExitCode is not (0 or 1) || counts.Count==0)
                    features["incomplete"]=1;
                else foreach (var (key,count) in counts)
                    features[key]=features.GetValueOrDefault(key)+count;
            }
            if (replays.Count==0) features["no-generation"]=1;
            foreach (var key in Groups(features))
            {
                if (!bins.TryGetValue(key,out var bin)) bins.Add(key,bin=[]);
                bin.Add((id,kind));
            }
            writer.WriteLine(JsonSerializer.Serialize(new { id, kind, features, replays }));
        }
        if (ids.Count==0) throw new InvalidDataException("No driver rows");
        var groups = bins.Select(pair => new {
            feature=pair.Key, drivers=pair.Value.Count,
            outcomes=pair.Value.GroupBy(x=>x.Kind).ToDictionary(g=>g.Key,g=>new {
                count=g.Count(), examples=g.Take(3).Select(x=>x.Id).ToArray() })
        });
        File.WriteAllText(Path.Combine(output,"groups.json"),JsonSerializer.Serialize(new {
            drivers=ids.Count, ledger=Files.Hash(ledger), compiler=Files.Hash(compiler),
            input=Files.Hash(Path.Combine(suite,"input.vc")), qualified=false, groups }));
        return 0;
    }
}
