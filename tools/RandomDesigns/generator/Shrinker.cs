using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>A change of a text: the characters from S up to but not including E become New.</summary>
public readonly record struct Edit(int S, int E, string New);

/// <summary>A module or interface of the source, with the parts between its ports and its end, as numbers of lines.</summary>
public sealed class Block
{
    public readonly int First, Last, Head; public readonly string Name; public readonly List<(int S, int E)> Parts = [];
    /// <summary>The outputs, and whether they are unpacked.</summary>
    public readonly Dictionary<string, bool> Outs = [];

    public Block(string[] ls, int first, int last, List<(int S, int E)> units)
    {
        (First, Last) = (first, last); Name = Regex.Match(ls[first], @"^(?:module|interface) (\w+)").Groups[1].Value;
        var k = first;
        while (k < last && !ls[k].TrimEnd().EndsWith(';')) k++;
        Head = k; var end = k;
        foreach (Match m in Regex.Matches(string.Join("\n", ls[first..(k + 1)]), @"\boutput .*?(\w+)((?: \[[^\]]*\])*)(?=, *(?:in|out)put|,$|\);)", RegexOptions.Multiline)) Outs[m.Groups[1].Value] = m.Groups[2].Length > 0;
        foreach (var (s, e) in units) if (s > end && e < last) { Parts.Add((s, e)); end = e; }
    }
}

/// <summary>
/// Shrinks a design while the difference stays. First it looks for the one signal that is wrong first, and keeps only what that depends
/// on. Then it cuts ports, blocks, lines and expressions. Cuts are edits of the text, so those that work are taken together.
/// Candidates with missing drivers, open inputs, races or unset values are left out, because two simulators may differ on those.
/// Read the result with that in mind: the shorter design can still have a new reason to differ.
/// </summary>
public sealed partial class Shrinker(Simulators sim, string partner)
{
    static readonly string[] Warnings = ["PINMISSING", "IMPLICIT", "MULTIDRIVEN", "UNDRIVEN", "SELRANGE"];
    /// <summary>Printed by a design that is cut down to one wrong signal.</summary>
    const string Signal = "\"RP SIG %m %0t %h\"";
    HashSet<string> usual = [];   // warnings that the first design has too, which then say nothing
    bool slang;   // slang judges what is legal, because Verilator itself refuses the first design
    bool slangToo;   // slang takes the first design as legal, so it has to take the result too

    static bool Is(string text, string pattern, RegexOptions o = 0) => Regex.IsMatch(text, pattern, o);
    static bool Starts(string text, string pattern) => Regex.IsMatch(text, $@"\A(?:{pattern})");
    static IEnumerable<string> All(string text, string pattern, int group = 0, RegexOptions o = 0) => Regex.Matches(text, pattern, o).Select(m => m.Groups[group].Value);
    static string Text(string[] ls, int first, int last) => string.Join("\n", ls[first..(last + 1)]);

    /// <summary>Whether a function never says what its result is: no return, and nothing is stored in its name.</summary>
    static bool NoResult(string function)
    {
        var head = function.TrimStart().Split('\n')[0]; var name = Regex.Match(head, @"(\w+)\s*[(;]").Groups[1].Value;
        return !function.Contains("return") && !Is(head, @"\bvoid\b|\bnew\b *[(;]") && !Is(function, $@"(?m)^(?!\s*function\b).*\b{name}\b[^=;]*[^=!<>;]?=[^=]");
    }

    /// <summary>Whether every variable of a combinational block starts with an assignment to all of it, and no read comes before.</summary>
    static bool Sound(string src)
    {
        const RegexOptions SM = RegexOptions.Singleline | RegexOptions.Multiline;
        if (All(src, @"^\s*function.*?endfunction", 0, SM).Any(NoResult)) return false;
        foreach (Match m in Regex.Matches(src, @"^  (always_comb|always @\(?\*\)?|always @\([^()]*\)) begin\n(.*?)^  end$", SM))
        {
            var head = m.Groups[1].Value;
            if (head.StartsWith("always @(") && head.Contains("edge")) continue;
            HashSet<string> ok = [];
            foreach (var l in m.Groups[2].Value.Split('\n'))
            {
                var t = Starts(l, @"\s*\{") ? Match.Empty : Regex.Match(l, @"^(\s*)([cx]\d+)(\S*) \S?= "); var n = t.Groups[2].Value;
                if (t.Success && !ok.Contains(n))
                {
                    if (n[0] == 'c' && (Is(l[t.Length..], $@"\b{n}\b") || t.Groups[3].Length > 0 || t.Groups[1].Value != "    ")) return false;
                    ok.Add(n);
                }
                else if (!t.Success) foreach (Match p in Regex.Matches(l, @"^\s*\{(c\d+), (c\d+)\} = ")) if (!ok.Contains(p.Groups[1].Value) || !ok.Contains(p.Groups[2].Value)) return false;
            }
        }
        return true;
    }

    /// <summary>The exit code of Verilator, and which of Warnings it gives for t.sv.</summary>
    (int, HashSet<string>) Lint(string folder)
    {
        if (slang) return (LegalBySlang(folder) ? 0 : 1, []);
        var r = Simulators.Sh([sim.Verilator, "--lint-only", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", .. Warnings.Select(w => $"-Wwarn-{w}"), "--top-module", "t", "t.sv"], folder, 20);
        return (r.Code, [.. All(r.Text, @"Warning-(\w+)", 1).Intersect(Warnings)]);
    }

    /// <summary>Whether slang (SLANG, which may be missing) takes t.sv as legal. A Windows program can't open files of WSL, so it gets the text.</summary>
    static bool LegalBySlang(string folder)
    {
        if (Environment.GetEnvironmentVariable("SLANG") is not { Length: > 0 } program) return false;
        return Simulators.Sh(["sh", "-c", "exec \"$0\" --single-unit --top t -Wnone --error-limit=0 - < t.sv", program], folder, 60, false).Code == 0;
    }

    /// <summary>Why a design has no class: what the answer "nothing" means.</summary>
    public string WhyNothing(string src) => !In(src, LegalBySlang) ? "nothing: slang doesn't take it as legal, or can't be run" : !Sound(src) ? "nothing: it reads a variable before a combinational block sets it" : "nothing";

    /// <summary>Learns from the first design who judges the others, and which warnings say nothing.</summary>
    void Begin(string src)
    {
        slang = false; (var code, usual) = In(src, Lint);
        if (code != 0) { slang = In(src, LegalBySlang); usual = []; }
        slangToo = code == 0 && In(src, LegalBySlang);
    }

    T In<T>(string src, Func<string, T> what)
    {
        var folder = sim.NewFolder("shrink_");
        try { File.WriteAllText(Path.Combine(folder, "t.sv"), src); return what(folder); }
        finally { try { Directory.Delete(folder, true); } catch (IOException) { } }
    }

    /// <summary>
    /// The class of the first thing that goes wrong, "same", or null for a design that proves nothing. front: only the front end runs.
    /// Not strict: the design need only be legal, because the fault is a refusal or a crash and no difference that two simulators may have.
    /// </summary>
    public string? Classify(string src, bool front = false, bool strict = true) => strict && !Sound(src) ? null : In(src, folder =>
    {
        var (code, warnings) = Lint(folder);
        if (code != 0 || strict && warnings.Except(usual).Any()) return null;
        if (front) return sim.Elaborate(folder) is not { } f ? "same" : slangToo && !LegalBySlang(folder) ? null : $"velosim {f.Kind}";
        foreach (var (name, kind, detail) in sim.Compare(folder, partner))
        {
            if (kind.StartsWith("same")) continue;
            if (slangToo && !LegalBySlang(folder)) return null;   // Verilator takes some that are not legal. Asked last, because most designs don't get here.
            // A process that never ran leaves a 0, which is another fault than a wrong number. Small designs slip from one to the other easily.
            var values = strict && src.Contains(Signal) ? Regex.Match(detail, @"(\w+) for (\w+)") : Match.Empty;
            var zeros = values.Success ? string.Concat(new[] { 1, 2 }.Select(k => values.Groups[k].Value.Trim('0') == "" ? " 0" : " 1")) : "";
            // Wrong only at the first clock is mostly a race at time 0 of what a cut left undriven, and not the fault that comes later.
            if (values.Success) zeros = (detail.Contains(" at the first clock") ? " at once" : " later") + zeros;
            // An x that appears only in the four-state model is another class than a wrong number.
            return $"{name} {kind}" + (partner == "four" && kind == "DIFFERENT" && detail.Split(" for ")[0].ToLowerInvariant().Split(": ")[^1].Contains('x') ? " x" : "") + zeros;
        }
        return "same";
    });

    // ---- the parts of a source
    static string Apply(string src, IEnumerable<Edit> edits)
    {
        foreach (var e in edits.OrderByDescending(e => e.S).ThenByDescending(e => e.E).ThenByDescending(e => e.New, StringComparer.Ordinal)) src = string.Concat(src.AsSpan(0, e.S), e.New, src.AsSpan(e.E));
        return src;
    }

    /// <summary>Where each line starts, and the end.</summary>
    static int[] Places(string[] ls) { var at = new int[ls.Length + 1]; for (var i = 0; i < ls.Length; i++) at[i + 1] = at[i] + ls[i].Length + 1; return at; }

    [GeneratedRegex(@"^\s*(end\b|endcase|endmodule|endfunction|endtask|endinterface|endpackage|endproperty|join)")] private static partial Regex Closes();
    [GeneratedRegex(@"^\s*\);$|^.*\)\);$")] private static partial Regex ClosesPorts();
    [GeneratedRegex(@"\bbegin\b(\s*:\s*\w+)?\s*$|^\s*(unique |priority )?case[zx]? ")] private static partial Regex Opens();
    [GeneratedRegex(@"^(module|interface|package|\s*function|\s*task|\s*property|\s*fork)\b")] private static partial Regex OpensToo();
    [GeneratedRegex(@"\bend\w*$")] private static partial Regex Ended();
    [GeneratedRegex(@"\bend(case|function|task|property)?$")] private static partial Regex EndedHere();
    [GeneratedRegex(@"[A-Za-z_]\w*")] private static partial Regex Word();
    [GeneratedRegex(@"^\s*(always|initial|final|assign|assert|cover|property|if|for|\w+: (assert|cover)|function|task|end|\$)")] private static partial Regex Process();
    [GeneratedRegex(@"^\s*assign (p\.)?o\w*\b")] private static partial Regex Output();
    [GeneratedRegex(@"^\s*(modport|typedef|import)\b")] private static partial Regex Kept();
    [GeneratedRegex(@"\$(display|write|error|warning|info|strobe|monitor|finish|fatal)")] private static partial Regex Prints();

    /// <summary>(first, last) of every line and every block.</summary>
    static List<(int S, int E)> Units(string[] ls)
    {
        List<(int, int)> o = []; Stack<int> st = [];
        for (var i = 0; i < ls.Length; i++)
        {
            var l = ls[i]; var closes = Closes().IsMatch(l);
            if (closes && st.Count > 0) o.Add((st.Pop(), i));
            if (ClosesPorts().IsMatch(l) && st.Count > 0 && ls[st.Peek()].EndsWith(" (")) { o.Add((st.Pop(), i)); continue; }
            var opens = l.EndsWith(" (") || Opens().IsMatch(l) || OpensToo().IsMatch(l) && !Ended().IsMatch(l);
            if (EndedHere().IsMatch(l) && !closes) opens = false;
            if (opens) st.Push(i);
            else if (!closes) o.Add((i, i));
        }
        return o;
    }

    static List<Block> Blocks(string[] ls)
    {
        var us = Units(ls).OrderBy(u => u.S).ThenByDescending(u => u.E).ToList();
        return [.. us.Where(u => ls[u.S].StartsWith("module ") || ls[u.S].StartsWith("interface ")).Select(u => new Block(ls, u.S, u.E, us))];
    }

    static Dictionary<string, Block> ByName(List<Block> ms) { Dictionary<string, Block> d = []; foreach (var m in ms) d[m.Name] = m; return d; }

    /// <summary>The text without what is in brackets.</summary>
    static string Flat(string text)
    {
        var o = new StringBuilder(); var depth = 0;
        foreach (var ch in text) if (ch is '(' or '[' or '{') depth++; else if (ch is ')' or ']' or '}') depth--; else if (depth == 0) o.Append(ch);
        return o.ToString();
    }

    /// <summary>The names in a text, without numbers, fields of structures, system functions and what a block or function declares for itself.</summary>
    static HashSet<string> Words(string text)
    {
        var ls = text.Split('\n'); HashSet<string> own = [];
        for (var i = 0; i < ls.Length; i++)
        {
            if (i == 0 && Starts(ls[i], @"\s*(function|task)")) own.UnionWith(All(ls[i], @"(\w+)(?: ?\[[^\]]*\])*(?=, |\);)", 1));
            else if (i > 0) own.UnionWith(All(ls[i], @"^\s+(?:static |automatic )?(?!return|else|end|begin|if|case|disable|assign|assert)[a-z][\w:]*(?: signed| unsigned)?(?: ?\[[^\]]*\])* (\w+)(?: ?\[[^\]]*\])*(?: =[^=]|;|,)", 1));
            if (i > 0 || ls[i].Contains("for")) own.UnionWith(All(ls[i], @"\b(?:int|genvar) (\w+)", 1));
        }
        return [.. Word().Matches(Regex.Replace(text, @"\d*'s?[bodh][0-9a-fA-FxXzZ?_]+|\$(?!root)\w+|""[^""]*""|(?<=\.)[fm]\d+\b|\b[fm]\d+:|\.(?:hi|lo)\b|\b(?:hi|lo):", " ")).Select(m => m.Value).Where(w => !own.Contains(w))];
    }

    /// <summary>The names that this part of a module declares or may write.</summary>
    static HashSet<string> Written(string text, Dictionary<string, Block> names) { var o = PlacesWritten(text, names); o.IntersectWith(Words(text)); return o; }

    static HashSet<string> PlacesWritten(string text, Dictionary<string, Block> names)
    {
        var first = Word().Match(text);
        if (!first.Success) return [];
        HashSet<string> o = [];
        void Given()   // what is connected to outputs, called o..., and to ports called p
        {
            foreach (Match m in Regex.Matches(text, $@"\.(?:{string.Join("|", names.Values.SelectMany(b => b.Outs.Keys).Distinct().Prepend("p"))})\("))
            {
                var k = m.Index + m.Length;
                for (var depth = 1; depth > 0 && k < text.Length; k++) depth += text[k] == '(' ? 1 : text[k] == ')' ? -1 : 0;
                o.UnionWith(Word().Matches(text[(m.Index + m.Length)..k]).Select(w => w.Value));
            }
        }
        if (names.ContainsKey(first.Value) && Starts(text, @"\s*\w+( #\(.*?\))? \w+.*?\("))   // an instance
        {
            var inst = Regex.Match(text, @"\A\s*\w+(?: #\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\))? (\w+)");
            if (inst.Success) o.Add(inst.Groups[1].Value);
            Given(); return o;
        }
        var f = Flat(text);
        if (!Process().IsMatch(text)) return [.. All(f, @"(\w+)\s*(?:=|,|;)", 1)];
        o.UnionWith(All(f, @"\b(?:function|task)\b[^;]*?(\w+)\s*;", 1)); o.UnionWith(All(text, @"\A\s*property (\w+)", 1));
        if (first.Value is "for" or "if") Given();   // instances in a loop
        foreach (var n in All(f, @"([\w.$]+)\s*(?:<=|[-+^|&]?=(?!=)|\+\+|--)", 1).Concat(All(f, @"(?:->|force|release)\s*([\w.$]+)", 1))) o.UnionWith(n.Split('.'));
        foreach (var l in All(text, @"\{([^={}]*)\}\s*<?=(?!=)", 1)) o.UnionWith(Word().Matches(l).Select(w => w.Value));
        foreach (var l in All(text, @"^\s*(?:\w+: |else |begin )*((?>[a-z_][\w.:]*)\(.*\));", 1, RegexOptions.Multiline))   // a call may write its arguments
            if (!Starts(l, @"(if|for|foreach|while|repeat|wait|case|assert|assign)\b")) o.UnionWith(Word().Matches(l).Select(w => w.Value));
        return o;
    }

    /// <summary>Deletes what the outputs of the module at the top don't depend on. prints: keep what prints.</summary>
    static List<Edit> Prune(string[] ls, bool prints = false)
    {
        var ms = Blocks(ls); var names = ByName(ms); var top = ms[^1];
        var parts = ms.Where(m => m != top).SelectMany(m => m.Parts.Select(p => (M: m, p.S, p.E, Text: Text(ls, p.S, p.E)))).ToList(); var does = parts.ConvertAll(p => Written(p.Text, names));
        var firsts = parts.ConvertAll(p => Word().Match(p.Text).Value); HashSet<string> inst = [];
        for (var i = 0; i < parts.Count; i++)
            if (names.ContainsKey(firsts[i]) && does[i].Count > 0 && Regex.Match(parts[i].Text, @"(\w+)( \[[^\]]*\])? \(") is { Success: true } w) inst.Add(w.Groups[1].Value);
        HashSet<string> need = Words(string.Join("\n", ls[top.First..top.Last])), live = [top.Name, .. need.Where(names.ContainsKey)]; HashSet<int> keep = [];
        // Modules with a signal that must stay, and those with an instance of one.
        HashSet<string> wanted = [.. parts.Where(p => p.Text.Contains("\"RP SIG")).Select(p => p.M.Name)];
        foreach (var _ in ms) for (var i = 0; i < parts.Count; i++) if (wanted.Contains(firsts[i])) wanted.Add(parts[i].M.Name);
        for (var grew = true; grew;)
        {
            grew = false;
            for (var i = 0; i < parts.Count; i++)
            {
                var (m, _, _, text) = parts[i];
                if (keep.Contains(i) || !live.Contains(m.Name)) continue;
                var process = Process().IsMatch(text);
                if (Output().IsMatch(text) || does[i].Any(n => need.Contains(n) && !(process && inst.Contains(n))) || text.Contains("\"RP SIG") || !process && wanted.Contains(firsts[i]) || Kept().IsMatch(text) || prints && Prints().IsMatch(text))
                { keep.Add(i); grew = true; var w = Words(text); need.UnionWith(w); live.UnionWith(w.Where(names.ContainsKey)); }
            }
            foreach (var m in ms.Where(m => live.Contains(m.Name)).ToList())
            {
                var w = Words(string.Join(" ", ls[m.First..(m.Head + 1)]));
                if (!w.IsSubsetOf(need)) { need.UnionWith(w); live.UnionWith(w.Where(names.ContainsKey)); grew = true; }
            }
        }
        var at = Places(ls);
        return [.. parts.Where((p, i) => !keep.Contains(i) && live.Contains(p.M.Name)).Select(p => (p.S, p.E)).Concat(ms.Where(m => !live.Contains(m.Name)).Select(m => (S: m.First, E: m.Last))).Select(x => new Edit(at[x.S], at[x.E + 1], ""))];
    }

    // ---- cuts
    static List<Edit> Whole(string src, IEnumerable<string> changed, bool prints = false)
    {
        var text = string.Join("\n", changed); return [new(0, src.Length, Apply(text, Prune(text.Split('\n'), prints)))];
    }

    /// <summary>The sides of the operators at the top level of an expression in brackets or not.</summary>
    static List<string> Terms(string text)
    {
        text = text.Trim();
        while (text.StartsWith('(') && text.EndsWith(')') && Flat(text) == "") text = text[1..^1].Trim();
        List<string> o = []; int depth = 0, last = 0;
        for (var i = 0; i < text.Length; i++)
        {
            depth += text[i] is '(' or '{' or '[' ? 1 : text[i] is ')' or '}' or ']' ? -1 : 0;
            if (depth == 0 && string.CompareOrdinal(text, i, " ^ ", 0, 3) == 0) { o.Add(text[last..i]); last = i + 3; }
        }
        return [.. o, text[last..]];
    }

    /// <summary>Only what one output, or one term of an output, or a block that prints depends on. The smallest first.</summary>
    static IEnumerable<List<Edit>> Cones(string src)
    {
        var ls = src.Split('\n'); List<List<Edit>> all = [];
        var outs = ls.Select((l, i) => (I: i, M: Regex.Match(l, @"^(\s*assign (?:p\.)?o\w* = )(.*);$"))).Where(x => x.M.Success).Select(x => (x.I, Head: x.M.Groups[1].Value, Value: x.M.Groups[2].Value)).ToList();
        void Only(Dictionary<int, string> changes, bool prints = false) => all.Add(Whole(src, ls.Select((l, i) => changes.GetValueOrDefault(i, l)), prints));
        Only([]); Only([], true);   // as it is
        foreach (var m in Enumerable.Reverse(Blocks(ls)))
        {
            var mine = outs.Where(x => m.First < x.I && x.I < m.Last).ToList();
            var zero = mine.Where(x => x.Value is not ("'0" or "'{default:'0}")).ToDictionary(x => x.I, x => x.Head + (m.Outs.GetValueOrDefault(Word().Matches(x.Head)[^1].Value) ? "'{default:'0};" : "'0;"));
            Only(zero, true); Only(zero);
            foreach (var x in mine.Where(x => zero.ContainsKey(x.I)))
            {
                var parts = Terms(x.Value);
                foreach (var t in parts.Count > 1 ? parts : [x.Value]) Only(new(zero) { [x.I] = $"{x.Head}({t});" });
                if (mine.Count > 1) Only(new() { [x.I] = zero[x.I] });
            }
        }
        return all.OrderBy(c => c[0].New.Length);
    }

    /// <summary>Cuts that print one signal and keep only what it depends on: the signals that differ first. One run prints all of them.</summary>
    IEnumerable<List<Edit>> FirstWrong(string src)
    {
        var ls = src.Split('\n'); var ms = Blocks(ls); var with = ls.ToArray(); HashSet<string> unpacked = [.. All(src, @"^\s*typedef struct \{.*\} (\w+);", 1, RegexOptions.Multiline)];
        const string kind = @"(?:logic|bit|int|byte|shortint|longint|integer|\w+_t)\b(?: signed| unsigned)?(?: ?\[[^\]]*\])*";
        foreach (var m in ms.SkipLast(1))
        {
            var found = Regex.Matches(string.Join(" ", ls[m.First..(m.Head + 1)]), $@"\b(?:in|out)put ({kind}) (\w+)(?=,|\);)").Concat(m.Parts.Where(p => p.S == p.E).SelectMany(p => Regex.Matches(ls[p.S], $@"^  ({kind}) (\w+)(?= =|;|,)")));
            var names = found.Where(x => !unpacked.Contains(x.Groups[1].Value.Split(' ')[0].Split('[')[0])).Select(x => x.Groups[2].Value).ToList();
            if (names.Count > 0) with[m.Last] = "  always @(t.clk) begin #3;\n" + string.Concat(names.Select(n => $"    $display(\"SIG {m.Name}.{n} %m %0t %h\", $time, {n});\n")) + "  end\n" + ls[m.Last];
        }
        if (partner == "arcilator") return [];   // it prints nothing
        var four = partner == "four";
        var (a, b) = In(string.Join("\n", with), folder =>
        {
            if (sim.Elaborate(folder) is not null) return (null, null);
            var x = sim.VeloSim(folder, outsideClock: four);
            var y = partner switch { "verilator" => sim.RunVerilator(folder), "verilator-O0" => sim.RunVerilator(folder, "-O0"), "icarus" => sim.Icarus(folder), _ => sim.VeloSim(folder, partner, Simulators.Models[partner], four) };
            return x.Kind == "ok" && y.Kind == "ok" ? (Values(x.Text), Values(y.Text)) : (null, null);
        });
        if (a is null || b is null) return [];
        Dictionary<(string, string, string), string> Values(string text)
        {
            Dictionary<(string, string, string), string> d = [];
            foreach (var w in text.Split('\n').Select(l => l.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries))) if (w.Length == 5 && w[0] == "SIG") d[(w[1], w[2], w[3])] = w[4];
            return d;
        }
        Dictionary<string, (long At, string Mine, string Other)> first = [];
        foreach (var ((n, where, time), v) in a)
            if (b.TryGetValue((n, where, time), out var u) && u != v && long.Parse(time) is var t && (!first.TryGetValue(n, out var old) || t < old.At)) first[n] = (t, v, u);
        var order = first.OrderBy(x => x.Value.At).ToList();
        if (order.Count > 0) Console.WriteLine("first wrong: " + string.Join("; ", order.Take(5).Select(x => $"{x.Key} at {x.Value.At} ({x.Value.Mine} for {x.Value.Other})")));
        List<List<Edit>> o = [];
        foreach (var (name, _) in order.Take(40))
        {
            var n = name[(name.IndexOf('.') + 1)..]; var m = ms.First(x => x.Name == name[..name.IndexOf('.')]);
            foreach (var zeros in new[] { ms.SkipLast(1), ms.SkipLast(1).TakeLast(1) })   // the other outputs as 0: of all modules, or only of the design, because the signal may depend on them
            {
                var text = ls.ToArray();
                foreach (var k in zeros)
                    for (var i = k.First; i < k.Last; i++)
                        if (Regex.Match(ls[i], @"^(\s*assign (?:p\.)?(o\w*) = ).*;$") is { Success: true } x && (k != m || x.Groups[2].Value != n)) text[i] = x.Groups[1].Value + (k.Outs.GetValueOrDefault(x.Groups[2].Value) ? "'{default:'0};" : "'0;");
                text[m.Last] = $"  always @(t.clk) #3 $display({Signal}, $time, {n});\n" + ls[m.Last]; o.Add(Whole(src, text));
            }
        }
        return o.OrderBy(c => c[0].New.Length);
    }

    /// <summary>A port less: an input becomes a constant, and an output a variable that nothing reads.</summary>
    static IEnumerable<List<Edit>> WithoutPorts(string src)
    {
        var ls = src.Split('\n'); var at = Places(ls);
        foreach (var m in Blocks(ls).SkipLast(1))
        {
            var head = Text(ls, m.First, m.Head); var open = head.LastIndexOf(") (", StringComparison.Ordinal); var ports = open >= 0 ? head[(open + 3)..] : "";
            int start = at[m.First] + head.Length - ports.Length, k = 0;
            foreach (var p in Regex.Split(ports, @",\s*(?=(?:input|output) )"))
            {
                var s = ports.IndexOf(p, k, StringComparison.Ordinal); k = s + p.Length; var q = Regex.Match(p, @"\A(input|output) (.*?)(\w+)((?: \[[^\]]*\])*)\s*(\);)?$", RegexOptions.Singleline);
                if (!q.Success || Regex.Count(ports, @"\b(?:in|out)put\b") < 2) continue;
                string name = q.Groups[3].Value, dims = q.Groups[4].Value, last = q.Groups[5].Value, value = dims != "" ? "'{default:'0}" : "'0";
                var (a, b) = last != "" ? (ports[..s].TrimEnd(',', ' ', '\n').Length, k - last.Length) : (s, k + Regex.Match(ports[k..], @"\A,?\s*").Length);
                List<Edit> edits = [new(start + a, start + b, ""), new(at[m.Head + 1], at[m.Head + 1], $"  {q.Groups[2].Value}{name}{dims}{(q.Groups[1].Value == "input" ? $" = {value}" : "")};\n")];
                foreach (Match c in Regex.Matches(src, $@"^  {m.Name}\b[^;]*;$", RegexOptions.Multiline))
                    foreach (Match x in Regex.Matches(c.Value, $@"\.{name}\("))
                    {
                        var e = x.Index + x.Length;
                        for (var depth = 1; depth > 0; e++) depth += c.Value[e] == '(' ? 1 : c.Value[e] == ')' ? -1 : 0;
                        int i = c.Index + x.Index, j = c.Index + e;
                        if (Regex.Match(src[j..], @"\A,\s*") is { Success: true } after) j += after.Length; else i = Regex.Replace(src[..i], @",\s*\z", "").Length;
                        edits.Add(new(i, j, ""));
                    }
                yield return edits;
            }
        }
    }

    static IEnumerable<List<Edit>> WithoutLines(string src)
    {
        var ls = src.Split('\n'); var at = Places(ls); var us = Units(ls).Order().ToList(); var names = ByName(Blocks(ls)); List<(double Size, List<Edit> Edits)> cuts = [];
        Edit Line(int s, int e) => new(at[s], Math.Min(at[e + 1], src.Length), "");
        // A variable without a first value, which gets one when what drives it goes.
        Dictionary<string, (int At, bool Unpacked)> bare = [];
        for (var i = 0; i < ls.Length; i++)
            if (Regex.Match(ls[i], @"^(  (?!wire|event|assign|import|typedef|return)[a-z][\w:]*(?: signed| unsigned)?(?: ?\[[^\]]*\])* (\w+)((?: \[[^\]]*\])*));$") is { Success: true } m) bare[m.Groups[2].Value] = (at[i] + m.Groups[1].Length, m.Groups[3].Length > 0);
        foreach (var (s, e) in us)
        {
            cuts.Add((e - s + 1, [Line(s, e)]));
            if (Starts(ls[s], @"  \S"))
            {
                var first = Written(Text(ls, s, e), names).Order(StringComparer.Ordinal).Where(n => bare.TryGetValue(n, out var b) && !(at[s] <= b.At && b.At < at[e + 1])).Select(n => new Edit(bare[n].At, bare[n].At, bare[n].Unpacked ? " = '{default:'0}" : " = '0")).ToList();
                if (first.Count > 0) cuts.Add((e - s + 1.5, [Line(s, e), .. first]));
            }
            if (e > s && !ls[s].EndsWith(" (")) cuts.Add((2, [Line(s, s), Line(e, e)]));
        }
        // Runs of neighbours, at the top level of a module and inside of blocks.
        OrderedDictionary<(int, int), List<(int S, int E)>> groups = []; Stack<int> st = [];
        foreach (var (s, e) in us.OrderBy(u => u.S).ThenByDescending(u => u.E))
        {
            while (st.Count > 0 && st.Peek() < s) st.Pop();
            if (!Starts(ls[s], @"\S")) { var key = (st.Count, st.Count > 0 ? st.Peek() : 0); if (!groups.TryGetValue(key, out var g)) groups[key] = g = []; g.Add((s, e)); }
            if (e > s) st.Push(e);
        }
        foreach (var g in groups.Values)
            foreach (var n in new[] { 32, 16, 8, 4, 2 })
                for (var i = 0; i <= g.Count - n; i += Math.Max(1, n / 2)) cuts.Add((g[i + n - 1].E - g[i].S + 1, [Line(g[i].S, g[i + n - 1].E)]));
        foreach (var (s, e) in us)   // a function that only returns 0
            if (e - s > 1 && Starts(ls[s], @"\s*function (?!automatic void|void)") && ls[s].EndsWith(';')) cuts.Add((e - s, [new(at[s + 1], at[e], "    return 0;\n")]));
        return cuts.OrderByDescending(c => c.Size).Select(c => c.Edits);
    }

    static IEnumerable<List<Edit>> ShorterExpressions(string src)
    {
        List<(int S, int E)> pairs = []; Stack<int> st = [];
        for (var i = 0; i < src.Length; i++) if (src[i] is '(' or '{' or '[') st.Push(i); else if (src[i] is ')' or '}' or ']' && st.Count > 0) pairs.Add((st.Pop(), i + 1));
        pairs = [.. pairs.OrderBy(t => t.S - t.E)];
        foreach (Match m in Regex.Matches(src, @"(?<= = )(?!'0;|0;)[^;\n]{3,}(?=;)")) { yield return [new(m.Index, m.Index + m.Length, "0")]; yield return [new(m.Index, m.Index + m.Length, "'0")]; }
        foreach (var (s, e) in pairs)
        {
            if (src[s] == '[') continue;
            var before = Regex.Match(src[Math.Max(0, s - 20)..s], @"(\d+'|\w+'|\$\w+|\w+)$"); var cast = before.Success; var from = s - before.Length;
            foreach (var (x, y) in pairs.Where(p => s < p.S && p.E < e && src[p.S] is '(' or '{').Take(3)) yield return [new(s, x, ""), new(y, e, "")];
            if (cast) yield return [new(from, s, "")];
            if (e - s > 3)
            {
                foreach (var v in src[s] == '(' ? new[] { "0", "1" } : ["1'b0"]) yield return [new(s, e, cast ? $"({v})" : v)];
                if (cast) yield return [new(from, e, "0")];
            }
            // Each side of an operator, and each item of a list.
            var body = src[(s + 1)..(e - 1)]; var depth = 0; List<(int X, int Y)> cut = [];
            for (var j = 0; j < body.Length; j++)
            {
                if (body[j] is '(' or '{' or '[') depth++;
                else if (body[j] is ')' or '}' or ']') depth--;
                else if (depth == 0 && body[j] == ',') cut.Add((j, j + 1));
                else if (depth == 0 && body[j] == ' ' && Operator().Match(body, j) is { Success: true } o && o.Index == j) cut.Add((j, j + o.Length));
            }
            foreach (var (x, y) in cut) { yield return [new(s + 1 + x, e - 1, "")]; yield return [new(s + 1, s + 1 + y, "")]; }
            List<int> parts = [0, .. cut.Where(c => body[c.X..c.Y].Contains(',')).Select(c => c.Y), body.Length + 1];
            if (parts.Count > 3)
            {
                for (var k = 0; k + 2 < parts.Count; k++) yield return [new(s + 1 + parts[k], s + 1 + parts[k + 1], "")];
                yield return [new(s + parts[^2], e - 1, "")];
            }
        }
    }
    [GeneratedRegex(@"\G [^\s\w]\S{0,2} ")] private static partial Regex Operator();

    static IEnumerable<List<Edit>> SmallerNames(string src)
    {
        foreach (Match m in Regex.Matches(src, @"\[(\d+):0\]")) foreach (var k in new[] { 7, 0 }) if (long.Parse(m.Groups[1].Value) > k) yield return [new(m.Index, m.Index + m.Length, $"[{k}:0]")];
        foreach (Match m in Regex.Matches(src, @"\b[a-z]+\d+\b(\[[^\[\]]*\])*")) yield return [new(m.Index, m.Index + m.Length, "0")];
    }

    /// <summary>Takes every cut that still fails. Several are tried at a time, and those that work are taken together if that works too.</summary>
    static string Climb(string src, Func<string, IEnumerable<List<Edit>>> candidates, Func<string, bool> test, int jobs, DateTime end, Action<string> save, HashSet<UInt128> tried)
    {
        var todo = candidates(src).ToList(); int at = 0, skipped = 0;
        bool Fails(string text)
        {
            if (text.Length >= src.Length) return false;
            var id = new UInt128(BitConverter.ToUInt64(SHA256.HashData(Encoding.UTF8.GetBytes(text)), 0), (ulong)text.Length);
            lock (tried) if (tried.Contains(id)) return false;
            if (test(text)) return true;
            lock (tried) tried.Add(id);
            return false;
        }
        while (DateTime.UtcNow < end && at < todo.Count)
        {
            var batch = todo.Skip(at).Take(jobs * 2).ToList(); at += batch.Count; var ok = new bool[batch.Count];
            Parallel.For(0, batch.Count, new ParallelOptions { MaxDegreeOfParallelism = jobs }, i => ok[i] = Fails(Apply(src, batch[i])));
            var good = batch.Where((_, i) => ok[i]).OrderBy(c => Apply(src, c).Length).ToList();
            if (good.Count == 0) { skipped += batch.Count; continue; }
            List<Edit> both = [.. good[0]];
            foreach (var c in good.Skip(1)) if (c.All(e => both.All(x => e.E <= x.S || x.E <= e.S))) both.AddRange(c);
            var one = Apply(src, good[0]); var all = Apply(src, both); src = all != one && Fails(all) ? all : one;
            save(src); todo = candidates(src).ToList(); at = skipped;
        }
        return src;
    }

    /// <summary>Shrinks a file into FILE with .min.sv at the end, and goes on from that if it is there.</summary>
    public void Shrink(string file, int jobs, int seconds)
    {
        var o = Path.ChangeExtension(file, ".min.sv"); var src = File.ReadAllText(File.Exists(o) ? o : file);
        Begin(src); var want = Classify(src); var start = DateTime.UtcNow;
        if (want is null && Classify(src, strict: false) is { } refused && !refused.Contains("DIFFERENT")) want = refused;   // a refusal or a crash is a fault in any legal design
        Console.WriteLine($"class: {want ?? "none"} {src.Count(c => c == '\n')} lines");
        if (want is null or "same") throw new Failed("nothing to shrink");
        // Changing a table without its expected literals would invent failures.
        if (want == "velosim lookup failed") return;
        // Hardware is made again with smaller sizes, which keeps its answers right. Cuts come after that, and not where the design itself says what is wrong.
        for (var less = true; less && DateTime.UtcNow < start.AddSeconds(seconds);)
        {
            less = false;
            foreach (var s in Hardware.Smaller(src)) if ((Classify(s, false, want.Contains("DIFFERENT")) ?? "").StartsWith(want)) { src = s; File.WriteAllText(o, src); Console.WriteLine(src.Split('\n')[0]); less = true; break; }
        }
        if (src.StartsWith(Hardware.Mark))
        {
            if (want.Contains("constraint")) { Console.WriteLine(src); return; }
            src = "// was" + src[2..]; Begin(src);
        }
        sim.RunSeconds = 5;   // these designs take far less than a second, and a cut can make one that never ends
        DateTime begun = DateTime.UtcNow, end = begun.AddSeconds(seconds); var size = 0; HashSet<UInt128> tried = []; bool front = want.StartsWith("velosim front end"), strict = want.Contains("DIFFERENT");
        (string Name, Func<string, IEnumerable<List<Edit>>> Of)[] ways = [("first wrong", s => strict && !s.Contains("\"RP SIG") ? FirstWrong(s) : []), ("cones", Cones), ("lines", WithoutLines), ("ports", WithoutPorts), ("expressions", ShorterExpressions), ("names", SmallerNames)];
        while (DateTime.UtcNow < end && size != src.Length)
        {
            size = src.Length;
            foreach (var (name, of) in ways)
            {
                var signal = src.Contains(Signal);   // the print of the wrong signal has to stay as it is
                src = Climb(src, of, s => (!signal || s.Contains(Signal)) && (Classify(s, front, strict) ?? "").StartsWith(want), jobs, end, s => File.WriteAllText(o, s), tried);
                if (strict && src.Contains(Signal) && name is "first wrong" or "cones") want = Classify(src, front, strict) ?? want;
                Console.WriteLine($"{(DateTime.UtcNow - begun).TotalSeconds:0} s {name} {src.Length} bytes {src.Count(c => c == '\n')} lines {tried.Count} useless cuts");
            }
        }
        File.WriteAllText(o, src);
        if (strict) _ = FirstWrong(src).Count();   // prints its signals
        Console.WriteLine(src);
    }

    /// <summary>What goes wrong with a design as it is.</summary>
    public string? ClassOf(string src) { Begin(src); return Classify(src) ?? (Classify(src, strict: false) is { } k && !k.Contains("DIFFERENT") ? k : null); }
}
