using System.Numerics;
using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>
/// A variation of a small design, to look for faults near a known one: one to four changes of a width, a sign, an operator, a constant,
/// a clock edge, or what surrounds an expression. The same text and seed always give the same variation. It may be illegal or prove
/// nothing, so hunter.cpp lets Verilator check it first.
/// </summary>
public static class Variation
{
    static readonly string[][] Operators = [["+", "-", "^", "|", "&"], ["<", ">", "<=", ">=", "==", "!="], ["<<", ">>", ">>>"], ["&&", "||"]];

    static string Put(string s, Capture c, string text) => string.Concat(s.AsSpan(0, c.Index), text, s.AsSpan(c.Index + c.Length));
    static Match? Any(Choices r, string s, string pattern, Func<Match, bool>? fits = null) { var all = Regex.Matches(s, pattern).Where(m => fits?.Invoke(m) ?? true).ToList(); return all.Count == 0 ? null : r.One(all); }

    static string? Width(Choices r, string s)
    {
        if (Any(r, s, @"\b(logic|bit|reg)( signed)? \[(\d+):0\]") is not { } m) return null;
        var n = int.Parse(m.Groups[3].Value); return Put(s, m.Groups[3], r.One([0, 6, 7, 8, 14, 15, 16, 30, 31, 32, 33, 62, 63, 64, 65, 94, 95, 96, 127, 128, n + 1, Math.Max(n - 1, 0)]).ToString());
    }

    static string? Sign(Choices r, string s) => Any(r, s, @"\b(logic|bit|reg)( signed)?(?= [\[a-z])") is { } m ? Put(s, m, m.Groups[1].Value + (m.Groups[2].Success ? "" : " signed")) : null;

    static string? Operator(Choices r, string s)
    {
        var m = Any(r, s, @"(?<=[\w)\]}]) (\S{1,3}) (?=[\w({~!&|^$-])", m => Operators.Any(g => g.Contains(m.Groups[1].Value))
            && !(m.Groups[1].Value == "<=" && Regex.IsMatch(s[Math.Max(0, m.Index - 60)..m.Index], @"(^|;|begin|\)|else)\s*[\w.\[\]:]+$")));   // not an assignment
        return m is null ? null : Put(s, m.Groups[1], r.One([.. Operators.First(g => g.Contains(m.Groups[1].Value)).Where(o => o != m.Groups[1].Value)]));
    }

    static string? Constant(Choices r, string s)
    {
        if (Any(r, s, @"\b(\d+)'(s?)([hd])([0-9a-f]+)\b") is not { } m || int.Parse(m.Groups[1].Value) is var w && w == 0) return null;
        var one = BigInteger.One; var v = r.One([0, 1, (one << w) - 1, one << (w - 1), (one << (w - 1)) - 1, r.Bits(w)]);
        return Put(s, m, $"{w}'{r.One(["s", ""])}h{Gen.Hex(v)}");
    }

    static string? Edge(Choices r, string s) => Any(r, s, @"\b(pos|neg)edge (?=clk)") is { } m ? Put(s, m.Groups[1], m.Groups[1].Value == "pos" ? "neg" : "pos") : null;

    /// <summary>Puts something around the right side of an assignment.</summary>
    static string? Around(Choices r, string s)
    {
        var hidden = Regex.Replace(s, @"\bfor \([^)]*\)|\bparameter [^;]*;|\blocalparam [^;]*;", x => new string('?', x.Length));
        if (Any(r, hidden, @"(?<![<>=!])(?: = | <= )([^;'""]*[\w)\]}]);") is not { } m || m.Groups[1].Value is var e && (e.Contains('?') || e.Trim().StartsWith("new"))) return null;
        return Put(s, m.Groups[1], r.One([$"$signed({e})", $"$unsigned({e})", $"{{{e}}}", $"(({e}) + 1'b1)", $"(({e}) >>> 1)", $"(1'b1 ? ({e}) : 8'sd86)", $"16'({e})", $"-({e})", $"~({e})", $"{{2{{{e}}}}}"]));
    }

    public static string Of(string s, BigInteger seed)
    {
        if (s.StartsWith(DriverChecks.Four, StringComparison.Ordinal)) return DriverChecks.Design(seed, true);
        if (s.StartsWith(DriverChecks.Prefix, StringComparison.Ordinal)) return DriverChecks.Design(seed, false);
        if (s.StartsWith(SystemChecks.Prefix, StringComparison.Ordinal)) return SystemChecks.Design(seed, s.Contains("// system functions, four-state", StringComparison.Ordinal));
        if (s.StartsWith(NameChecks.Prefix, StringComparison.Ordinal)) return NameChecks.Design(seed);
        // Vary the table and its expected literals together.
        if (s.StartsWith("// lookup checks,") && s.Contains(", with array-refs", StringComparison.Ordinal)) return LookupChecks.ArrayRefs(seed);
        if (s.StartsWith("// lookup checks,")) return LookupChecks.Design(seed, s.Contains(", with mixed-records", StringComparison.Ordinal));
        int start = s.IndexOf(LookupChecks.Start, StringComparison.Ordinal);
        int end = s.IndexOf(LookupChecks.End, StringComparison.Ordinal);
        if (start >= 0 && end > start)
            return s[..start] + LookupChecks.Block(new Choices(seed), standalone: false) + s[(end + LookupChecks.End.Length)..];
        if (Hardware.Again(s, (long)seed) is { } again) return again;
        var r = new Choices(seed); Func<Choices, string, string?>[] ways = [Width, Sign, Operator, Constant, Edge, Around, Width, Around]; var todo = r.Between(1, 4);
        for (var tries = 0; tries < 40 && todo > 0; tries++) if (r.One(ways)(r, s) is { } changed) { s = changed; todo--; }   // null: nothing of this kind here
        return s;
    }
}
