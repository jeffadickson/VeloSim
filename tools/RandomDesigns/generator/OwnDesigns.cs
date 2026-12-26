using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>
/// Makes one file out of each testbench of a repository, for Hunter: its modules, packages and included files, with a top module t.
/// A testbench is a module without ports in a file that calls $finish. Reads the repository only. Prints what each one lacks.
/// </summary>
public static class OwnDesigns
{
    const RegexOptions Lines = RegexOptions.Multiline;
    static string Bare(string text) => Regex.Replace(text, @"//[^\n]*|/\*.*?\*/|""(?:\\.|[^""\\\n])*""", " ", RegexOptions.Singleline);

    public static void Make(string repository, string to, string? skip)
    {
        repository = Path.GetFullPath(repository).TrimEnd('/'); Directory.CreateDirectory(to); string Short(string f) => Path.GetRelativePath(repository, f).Replace('\\', '/');
        var all = Directory.GetFiles(repository, "*", new EnumerationOptions { RecurseSubdirectories = true, AttributesToSkip = 0 }).Where(f => !Short(f).Split('/').Contains(".git")).Order(StringComparer.Ordinal).ToList();
        bool Header(string f) => Path.GetExtension(f) is ".vh" or ".svh";
        var files = all.Where(f => (Header(f) || Path.GetExtension(f) is ".v" or ".sv") && (skip is null || !Regex.IsMatch(Short(f), skip))).ToDictionary(f => f, f => File.ReadAllText(f).ReplaceLineEndings("\n"));
        var clean = files.ToDictionary(f => f.Key, f => Bare(f.Value)); Dictionary<string, List<string>> home = [];   // the files that define a name
        foreach (var f in files.Keys.Where(f => !Header(f)))
            foreach (Match m in Regex.Matches(clean[f], @"^\s*(?:module|package|interface|program)\s+(?:automatic\s+|static\s+)?(\w+)", Lines)) { if (!home.TryGetValue(m.Groups[1].Value, out var h)) home[m.Groups[1].Value] = h = []; h.Add(f); }

        // The one whose path shares most with this file's.
        string Near(string f, IEnumerable<string> among) => among.MaxBy(g => (g == f, Path.GetDirectoryName(g) == Path.GetDirectoryName(f), g.Split('/').Zip(f.Split('/')).Count(x => x.First == x.Second), g.Split('/').Contains("rtl")))!;

        string Includes(string f, string text, SortedSet<string> missing, string[] seen) => Regex.Replace(text, @"^[ \t]*`include\s+""([^""]+)""[^\n]*", m =>
        {
            var name = m.Groups[1].Value; var found = files.Keys.Where(g => Path.GetFileName(g) == Path.GetFileName(name) && g.EndsWith(name.TrimStart('.', '/'))).ToList();
            if (found.Count == 0 || seen.Contains(name)) { missing.Add("file " + name); return ""; }
            var g = Near(f, found); return Includes(g, files[g], missing, [.. seen, name]);
        }, Lines);

        foreach (var (f, t) in clean)
        {
            if (Header(f) || !t.Contains("$finish") && !t.Contains("$fatal")) continue;
            var tops = Regex.Matches(t, @"^\s*module\s+(\w+)([^;]*);", Lines).Where(m => !Regex.IsMatch(m.Groups[2].Value, @"\b(input|output|inout)\b") && Regex.IsMatch(m.Groups[2].Value, @"\A\s*(#\s*\(.*\))?\s*(\(\s*\))?\s*\z", RegexOptions.Singleline)).Select(m => m.Groups[1].Value).ToList();
            foreach (var top in tops)
            {
                if (home[top].Count > 1 && Regex.IsMatch(t, $@"\b{top}\s+(?:#|\w+\s*\()")) continue;
                List<(string File, string Text)> order = []; SortedSet<string> missing = new(StringComparer.Ordinal); HashSet<string> visited = [];
                void Visit(string g)
                {
                    if (!visited.Add(g)) return;
                    var text = Includes(g, files[g], missing, []); var b = Bare(text);
                    // Instances, packages and interface ports.
                    var used = Regex.Matches(b, @"\b([A-Za-z_]\w*)\s*(?:#\s*\(|::|\.\s*\w+\s+\w+\s*[,)]|\s\w+\s*(?:\[[^\]]*\]\s*)?\()").Select(m => m.Groups[1].Value).Distinct().Where(home.ContainsKey).Order(StringComparer.Ordinal);
                    foreach (var name in used) if (!home[name].Contains(g)) Visit(Near(g, home[name]));
                    foreach (Match m in Regex.Matches(b, @"^\s*(?!(?:module|else|begin|end|if|case|return|assign|function|task|class|typedef|package|interface)\b)([A-Za-z_]\w*)\s+(?:#\s*\(.*?\)\s*)?[A-Za-z_]\w*\s*\(\s*\.", Lines | RegexOptions.Singleline))
                        if (!home.ContainsKey(m.Groups[1].Value)) missing.Add("module " + m.Groups[1].Value);
                    order.Add((g, Regex.Replace(text, @"(\$readmem[hb]\s*\(\s*)""([^""]+)""", m =>   // memory files are named from the place where the author runs it
                    {
                        var found = all.Where(d => Path.GetFileName(d) == Path.GetFileName(m.Groups[2].Value)).ToList();
                        if (found.Count == 0) { missing.Add("file " + m.Groups[2].Value); return m.Value; }
                        return $"{m.Groups[1].Value}\"{Near(g, found)}\"";
                    })));
                }
                Visit(f);
                var name = Regex.Replace($"{Path.GetFileName(repository)}_{Path.ChangeExtension(Short(f), null)}", @"\W+", "_") + (tops.Count == 1 ? "" : "_" + top);
                var whole = string.Concat(order.Select(x => $"`resetall\n`timescale 1ns/1ps\n// {Short(x.File)}\n{x.Text}\n"));
                File.WriteAllText(Path.Combine(to, name + ".sv"), whole + $"module t; {top} own(); endmodule\n");
                Console.WriteLine($"{name} {order.Count} files {whole.Count(c => c == '\n')} lines {string.Join("; ", missing)}");
            }
        }
    }
}
