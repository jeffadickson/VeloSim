using System.Numerics;

namespace RandomDesigns;

/// <summary>Types, constants, expressions and statements.</summary>
public sealed partial class Gen
{
    readonly Choices r;
    readonly string title; readonly double size; readonly bool four, knownFaults, plain;
    readonly Dictionary<string, double> style = [];
    readonly List<St> structs = []; readonly List<Us> ustructs = []; readonly List<Un> unions = []; readonly List<En> enums = []; readonly List<Vec> named = [];
    List<Fn> pkgFuncs = []; List<(string Name, int W, bool Signed)> pkgParams = [], modParams = []; List<(string Name, int W)> maskParams = [];
    readonly List<List<string>> modules = [];
    readonly SortedSet<int> casts = [];   // widths that need a type of their own, because only a cast to a type takes a stream
    int names, W; string delay = "", pre = "", edge2 = ""; bool use2, rst0, sampled;

    static readonly Vec INT = new(32, true, word: "int"), BYTE = new(8, true, word: "byte"), LONG = new(64, true, word: "longint");
    static Vec BITS(int w, string kind = "bit") => new(w, word: $"{kind} [{w - 1}:0]");

    /// <summary>Functions of c_functions.cpp: arguments, result or output.</summary>
    static readonly Fn[] CFunctions =
    [
        new("c_mix", [INT, INT], INT), new("c_byte", [BYTE], BYTE), new("c_short", [new Vec(16, true, word: "shortint"), new Vec(8, word: "byte unsigned")], new Vec(16, true, word: "shortint")),
        new("c_long", [LONG, INT], LONG), new("c_parity", [BITS(70)], new Vec(1, word: "bit")), new("c_next", [BITS(100)], null, BITS(100)), new("c_not", [BITS(40, "logic")], null, BITS(40, "logic")),
    ];

    static readonly string[] Styles =
    [
        "wide", "signed", "arrays", "structs", "pieces", "merge", "latch", "neg", "gate", "div", "async", "partial", "inst", "func", "genfor", "params", "loops", "usel", "enum", "mem", "iface", "task", "clk2",
        "delay", "ranges", "union", "pack", "math", "hoist", "genif", "instarr", "words", "named", "hier", "derived", "rst0", "syncreset", "assert", "import", "text", "containers", "process", "bounds", "joined",
        "tied", "knots", "writers", "many", "clocks", "reports", "calls", "forces", "fields", "choices", "objects", "stores", "buses",
        "waits", "drives", "far", "decided", "rows", "scratch", "constraints", "nets", "gates", "streams", "events", "patterns", "texts", "reals", "tables",
    ];

    public Gen(Choices choices, BigInteger seed, double size, bool four, bool knownFaults, bool plain, string with = "")
    {
        r = choices; title = seed.ToString(); this.size = size; this.four = four; this.knownFaults = knownFaults; this.plain = plain;
        foreach (var k in Styles) style[k] = r.Fraction();
        var wanted = with.Split(',', StringSplitOptions.RemoveEmptyEntries).ToHashSet();
        // Small designs about one thing: apart from it, only kinds of types.
        if (wanted.Remove("only")) foreach (var k in Styles.Except("arrays structs union words enum named signed wide ranges".Split(' '))) style[k] = 0;
        foreach (var k in wanted) style[k] = 0.95;
        // Verilator 5.050 stores to another element or bit when an index is outside. tests/native checks all forms.
        if (!knownFaults && !with.Contains("far")) style["far"] = 0;
        void Without(string keys) { foreach (var k in keys.Split(' ')) style[k] = 0; }
        if (four)
        {
            Without("neg clk2 delay rst0 assert import containers process bounds many clocks reports calls objects stores buses waits events patterns texts reals tables drives far rows constraints");
            // Four-state models refuse some designs with arrays, so half of the designs go without them.
            if (!seed.IsEven) Without("arrays structs union mem words math async instarr named ranges");
        }
        // Only what Icarus 12 reads.
        if (plain) Without("structs union arrays mem words enum named math task delay iface hier derived assert import text containers process bounds joined knots writers many reports calls tied ranges instarr merge neg clk2 hoist rst0 syncreset clocks objects stores buses waits drives far decided rows scratch constraints");
        // Logic that can never change is removed only in designs without assertions, so half of the designs with much of it have none.
        if (style["tied"] > 0.5 && !seed.IsEven) style["assert"] = 0;
    }

    readonly SortedSet<string> used = new(StringComparer.Ordinal);   // the kinds of code in this design, which its first line names
    bool On(string k, double scale = 1.0) { var on = r.Fraction() < style[k] * scale; if (on) used.Add(k); return on; }
    bool P(double x) => r.Fraction() < x;
    string New(string start) => $"{start}{++names}";
    T Pick<T>(params T[] of) => r.One(of);
    int Between(int first, int last) => r.Between(first, last);
    string Mask(int w, string of = "01?") => $"{w}'b" + string.Concat(Enumerable.Range(0, w).Select(_ => r.One(of)));
    static string Join(IEnumerable<string> x) => string.Join(", ", x);
    static List<T> Times<T>(int n, Func<T> make) { var x = new List<T>(n); for (var i = 0; i < n; i++) x.Add(make()); return x; }
    /// <summary>The design of a seed. The same arguments always give the same design.</summary>
    public static string Make(BigInteger seed, double size, bool four, bool knownFaults, bool plain, string with = "") =>
        with == "drivers" ? DriverChecks.Design(seed, four) :
        with == "system-functions" ? SystemChecks.Design(seed, four) :
        with == "names" ? NameChecks.Design(seed) :
        with == "array-refs" ? LookupChecks.ArrayRefs(seed) :
        with is "lookups" or "mixed-records" ? LookupChecks.Design(seed, with == "mixed-records") :
        with.StartsWith("hardware") ? Hardware.Make((long)seed, with) : new Gen(new Choices(seed), seed, size, four, knownFaults, plain, with).Design();

    /// <summary>Starts work on a thread with a large stack, because expressions and statements nest.</summary>
    public static Thread LargeStack(Action work) { var t = new Thread(() => work(), 256 << 20); t.Start(); return t; }

    internal static string Hex(BigInteger v) => v.IsZero ? "0" : v.ToString("x").TrimStart('0');

    // ---- types
    int Width() => On("wide", 0.35) ? Pick(33, 40, 63, 64, 65, 66, 72, 96, 100, 127, 128, 129, 130, 160, 200) : Pick(1, 1, 1, 2, 3, 4, 5, 7, 8, 8, 9, 12, 16, 16, 17, 24, 31, 32, 32);

    Vec NewVec(bool paramOk = false)
    {
        if (paramOk && On("params", 0.3)) return new Vec(W, On("signed", 0.4), true);
        if (enums.Count > 0 && On("enum", 0.25)) return r.One(enums);
        if (named.Count > 0 && On("named", 0.25)) return r.One(named);
        if (P(0.06)) return new Vec(32, true, word: "int");
        if (P(0.03)) return new Vec(8, true, word: "byte");
        if (P(0.03)) return new Vec(64, true, word: "longint");
        var w = Width(); return new Vec(w, On("signed", 0.5));
    }

    /// <summary>Gives the dimension of t another range.</summary>
    Ty Range(Ty t)
    {
        if (t is Ranged x && On("ranges", 0.6) && !(t is Vec v && (v.W == 1 || v.Word is not null || v.Param))) { x.Off = Pick(0, 0, 1, 2, 5); x.Asc = P(0.4); x.Short = P(0.5); }
        return t;
    }

    Ty PackedType(bool paramOk = false) => Range(PackedType0(paramOk));
    Ty NewType(bool paramOk = false) => Range(NewType0(paramOk));
    List<Vec> NamedAndEnums() => [.. named, .. enums];

    /// <summary>A packed array of a named type. Verilator 5.050 takes one of a signed type for signed, which it isn't (IEEE 1800-2023 7.4.1).</summary>
    Ty NamedArray(int[] sizes, Vec t) => t.Signed && !knownFaults ? t : new Pk(r.One(sizes), 0, t);

    /// <summary>What an unpacked array can hold. Verilator 5.050 refuses most patterns of packed arrays of an enumeration.</summary>
    Ty Element() => Held(PackedType());
    Ty Held(Ty t) => t is Pk && t.HoldsEnum() && !knownFaults ? NewVec() : t;

    Ty PackedType0(bool paramOk)
    {
        if (structs.Count > 0 && On("structs", 0.3)) return r.One(structs);
        if (unions.Count > 0 && On("union", 0.3)) return r.One(unions);
        if (named.Count + enums.Count > 0 && On("named", 0.2)) { var t = r.One(NamedAndEnums()); return NamedArray([2, 3, 4, 5], t); }
        if (On("arrays", 0.25)) { var n = Pick(2, 3, 4, 4, 5, 8); return new Pk(n, On("wide") ? Pick(1, 2, 4, 7, 8, 16, 33, 36, 64, 68) : Pick(1, 2, 3, 4, 8, 8, 9)); }
        if (structs.Count > 0 && On("structs", 0.12)) { var n = Pick(2, 3, 4); return new PkSt(n, r.One(structs)); }
        return NewVec(paramOk);
    }

    Ty NewType0(bool paramOk)
    {
        if (On("arrays", 0.22)) { var n = Pick(2, 3, 4, 4, 5, 8, 16); return new Ua(n, Element()); }
        if (ustructs.Count > 0 && On("structs", 0.12)) return r.One(ustructs);
        return PackedType(paramOk);
    }

    void MakeStructs()
    {
        for (int i = 0, n = Between(1, 3); i < n; i++)
        {
            var fs = new List<(string, Ty)>();
            for (int j = 0, k = Between(2, 5); j < k; j++)
            {
                Ty t;
                if (structs.Count > 0 && P(0.2)) t = r.One(structs);
                else if (P(0.2)) { var m = Pick(2, 3, 4); t = new Pk(m, Pick(2, 4, 8, 9)); }
                else if (named.Count + enums.Count > 0 && On("named", 0.5)) { t = r.One(NamedAndEnums()); if (P(0.4)) t = NamedArray([2, 3, 4], (Vec)t); }
                else { var w = Width(); t = new Vec(w, On("signed", 0.3)); }
                fs.Add(($"f{j}", t));
            }
            structs.Add(new St($"s{i}_t", fs));
        }
        for (int i = 0, n = On("union") ? Between(1, 2) : 0; i < n; i++)
        {
            var w = Pick(8, 12, 16, 24, 32, 36, 64, 72, 128); List<Ty> fs = [new Vec(w, On("signed", 0.4))];
            foreach (var k in r.Some([2, 4, 3, 8], 2)) if (w % k == 0) fs.Add(new Pk(k, w / k));
            var a = Between(1, w - 1); var hi = new Vec(w - a, On("signed", 0.4)); var half = new St($"h{i}_t", [("hi", hi), ("lo", new Vec(a, On("signed", 0.4)))]);
            fs.Add(half); fs.AddRange(structs.Where(x => x.W == w)); structs.Add(half); r.Shuffle(fs);
            unions.Add(new Un($"n{i}_t", [.. fs.Select((t, j) => ($"m{j}", t))]));
        }
        if (P(0.4) && !plain) { var k = Between(2, 4); ustructs.Add(new Us("u0_t", [.. Times(k, () => PackedType()).Select((t, j) => ($"f{j}", t))])); }
    }

    void MakeEnums()
    {
        for (int i = 0, n = On("enum") ? Between(1, 2) : 0; i < n; i++)
        {
            var w = Pick(1, 2, 2, 3, 3, 4, 8); var vs = r.Some([.. Enumerable.Range(0, 1 << w)], Math.Min(1 << w, Between(2, 6)));
            enums.Add(new En($"e{i}_t", w, [.. vs.Select((v, j) => ($"E{i}_{j}", (BigInteger)v))], On("signed", 0.4)));
        }
        for (int i = 0, n = On("named") ? Between(1, 3) : 0; i < n; i++) { var w = Math.Min(Width(), 72); named.Add(new Vec(w, P(0.6), word: $"v{i}_t")); }
    }

    List<string> Typedefs()
    {
        static string S(Ty t) => t.Signed ? "signed " : "";
        List<string> o = [.. enums.Select(e => $"typedef enum logic {S(e)}[{e.W - 1}:0] {{{Join(e.Labels.Select(l => $"{l.Name} = {e.W}'{(e.Signed ? "sh" : "h")}{Hex(l.Value)}"))}}} {e.Word};")];
        o.AddRange(named.Select(v => $"typedef logic {S(v)}[{v.W - 1}:0] {v.Word};"));
        foreach (var s in new List<Fielded>([.. structs, .. unions, .. ustructs]))
            o.Add($"typedef {(s is Un ? "union" : "struct")} {(s is Us ? "" : "packed ")}{{{string.Join(" ", s.Fields.Select(f => $"{f.Type.Decl()} {f.Name};"))}}} {s.Decl()};");
        return o;
    }

    // ---- constants
    string Const(int w, bool signed = false)
    {
        var v = Pick<BigInteger>(0, 1, (BigInteger.One << w) - 1, BigInteger.One << (w - 1), r.Bits(w), r.Bits(w), r.Bits(w));
        var b = w <= 32 ? r.One("hhd") : 'h';
        return $"{w}'{(signed ? "s" : "")}{b}{(b == 'h' ? Hex(v) : v.ToString())}";
    }

    static bool Zeroed(Ty t) => t is St or PkSt or Un;   // Verilator misses that a default goes on to the fields of a structure

    string Init(Ty t)
    {
        if (t is Ua a && a.E.HoldsEnum() && a.E is not En) { var v = Init(a.E); return "'{" + Join(Enumerable.Repeat(v, a.N)) + "}"; }
        if (t is Ua u) return "'{default:" + (Zeroed(u.E) ? "'0" : Init(u.E)) + "}";
        if (t is Us us) return "'{" + Join(us.Fields.Select(f => Init(f.Type))) + "}";
        if (t is En e) return P(0.8) ? r.One(e.Labels).Name : $"{e.Word}'({Const(e.W)})";
        if (P(0.25)) return "'0";
        if (t is St s && P(0.4)) return "'{" + Join(s.Fields.Select(f => $"{f.Name}:{Init(f.Type)}")) + "}";
        return t.Param() ? Const(8) : Const(t.W, t.Signed);
    }

    // ---- reads
    /// <summary>An index that is always below n.</summary>
    string Index(int n, Ctx c, int d = 0)
    {
        var ls = c.Loops.Where(l => l.N <= n).ToList();
        if (ls.Count > 0 && P(0.6)) return r.One(ls).Name;
        if (P(0.35)) return r.Below(n).ToString();
        var k = 31 - int.LeadingZeroCount(n);
        if (n == 1 << k && k > 0)
        {
            var v = c.Sigs.Where(s => s.T is Vec { Word: null } x && x.W >= k).ToList();
            if (v.Count > 0)
            {
                var s = r.One(v); c.Read[s.Name] = s; var t = (Vec)s.T; var lo = Between(0, t.W - k);
                return t.W > 1 || t.Signed ? s.Name + t.Part(lo + k - 1, lo) : s.Name;
            }
        }
        return $"(32'(unsigned'({Expr(Math.Max(d - 1, 0), c).E})) % {n})";
    }

    /// <summary>Text, width and sign of a packed piece of a place.</summary>
    (string E, int W, bool S) Sub(string name, Ty t, Ctx c, int d)
    {
        if (t is Ua u) return Sub($"{name}[{u.At(Index(u.N, c, d))}]", u.E, c, d);
        if (t is Us us) { var (n, x) = r.One(us.Fields); return Sub($"{name}.{n}", x, c, d); }
        if (P(0.45)) return (name, t.W, t.Signed);
        if (t is Fielded f) { var (n, x) = r.One(f.Fields); return Sub($"{name}.{n}", x, c, d); }
        if (t is Several s) return Sub($"{name}[{s.At(Index(s.N, c, d))}]", s.E, c, d);
        var v = (Vec)t;
        if (v.W == 1 || v.Word is not null || Ask.IsPart(name)) return (name, v.W, v.Signed);
        var q = r.Fraction();
        if (q < 0.35) { var hi = r.Below(v.W); var lo = Between(0, hi); return (name + v.Part(hi, lo), hi - lo + 1, false); }
        if (q < 0.65) return ($"{name}[{v.At(Index(v.W, c, d))}]", 1, false);
        if (q < 0.85)
        {
            var k = Between(1, Math.Min(v.W, 40));
            if (P(0.25)) return ($"{name}[({(v.W > k ? Index(v.W - k + 1, c, d) : "0")}) + {k - 1 + v.Off} -: {k}]", k, false);
            return ($"{name}[{v.At(v.W > k ? Index(v.W - k + 1, c, d) : "0")} +: {k}]", k, false);
        }
        return (name, v.W, v.Signed);
    }

    (string E, int W, bool S) Leaf(Ctx c, int d = 0)
    {
        var q = r.Fraction();
        if (c.Locals.Count > 0 && q < 0.25) { var (n, t) = r.One(c.Locals); return Sub(n, t, c, d); }
        if (c.Loops.Count > 0 && q < 0.32) return (r.One(c.Loops).Name, 32, true);
        if (q < 0.42 || c.Sigs.Count == 0) { var w = P(0.3) ? Width() : Between(1, 16); var sg = On("signed", 0.4); return (Const(w, sg), w, sg); }
        if (enums.Count > 0 && q < 0.44 && On("enum")) { var e = r.One(enums); return (r.One(e.Labels).Name, e.W, e.Signed); }
        if (modParams.Count > 0 && q < 0.46) return r.One(modParams);
        var s = P(0.3) ? r.One(c.Sigs[Math.Max(0, c.Sigs.Count - 6)..]) : r.One(c.Sigs);
        c.Read[s.Name] = s;
        return Sub(s.Name, s.T, c, d);
    }

    // ---- expressions
    string Bit(int d, Ctx c)
    {
        var (e, w, _) = Expr(d, c);
        return w == 1 ? e : Pick($"(|{e})", $"(^{e})", $"({e} != 0)", $"(&{e})");
    }

    (string E, int W, bool S) Expr(int d, Ctx c)
    {
        if (d <= 0 || P(0.12)) return Leaf(c, d);
        var q = r.Fraction();
        (string E, int W, bool S) X(int k = 1) => Expr(d - k, c);
        if (q < 0.30)
        {
            var a = X(); var b = X(); var op = Pick("+", "-", "&", "|", "^", "^", "+", "-", "*", "~^");
            if (op == "*" && (a.W + b.W > 140 && !On("math") || Math.Max(a.W, b.W) > 256)) op = "^";
            return ($"({a.E} {op} {b.E})", Math.Max(a.W, b.W), a.S && b.S);
        }
        if (q < 0.42) { var a = X(); var b = X(); return ($"({a.E} {Pick("==", "!=", "<", "<=", ">", ">=")} {b.E})", 1, false); }
        if (q < 0.50)
        {
            var a = X(); var op = Pick("<<", ">>", ">>>", "<<<", ">>>"); string b;
            var calm = op == ">>>" && a.S && !knownFaults;   // Verilator 5.050 makes 0 of a negative number that is shifted by a constant of 32 or more (57)
            if (P(0.4)) b = r.Below(calm ? Math.Min(a.W + 2, 32) : a.W + 2).ToString();
            else { var x = X(2); b = x.W > 5 && (P(0.7) || calm && !c.Sigs.Any(s => x.E.Contains(s.Name))) ? $"5'({x.E})" : x.E; }
            // Verilator 5.050 loses bits when something narrower reads a shift to the right of rows. Braces around the rows prevent that.
            if (op[0] == '>' && !a.S && !knownFaults && c.Sigs.Any(s => s.T is Pk && a.E.Contains(s.Name))) a.E = $"{{{a.E}}}";
            return ($"({a.E} {op} {b})", a.W, a.S);
        }
        if (q < 0.60) { var a = X(); var b = X(); return ($"({Bit(d - 2, c)} ? {a.E} : {b.E})", Math.Max(a.W, b.W), a.S && b.S); }
        if (q < 0.70)
        {
            var ps = Times(P(0.15) ? 1 : Between(2, 4), () => X(Pick(1, 2)));
            // Loop variables and unsized numbers have a width too, so all parts are legal.
            if (ps.Sum(p => p.W) > 260) ps = ps[..1];
            return ("{" + Join(ps.Select(p => p.E)) + "}", ps.Sum(p => p.W), false);
        }
        if (q < 0.73) { var a = X(); var n = Between(2, 5); return a.W * n > 260 ? a : ($"{{{n}{{{a.E}}}}}", a.W * n, false); }
        if (q < 0.79) { var a = X(); var op = Pick("~", "-", "!", "&", "|", "^", "~&", "~|", "~^"); return op is "~" or "-" ? ($"({op}{a.E})", a.W, a.S) : ($"({op}{a.E})", 1, false); }
        if (q < 0.84)
        {
            var a = X(); var n = Width();
            return n < a.W && a.E.Contains(">>") ? a : ($"{n}'({a.E})", n, a.S);   // Verilator 5.050 loses bits of a narrower cast of a shift
        }
        if (q < 0.89) { var a = X(); return style["signed"] < 0.2 ? a : P(0.7) ? ($"$signed({a.E})", a.W, true) : ($"$unsigned({a.E})", a.W, false); }
        if (q < 0.91)
        {
            var a = X(); var b = X();
            if (Math.Max(a.W, b.W) > 64 && !On("math")) return a;
            // An odd divisor is never zero.
            if (b.W == 1 && b.S || b.S && b.W < 3) return a;
            return ($"({a.E} {r.One("/%")} ({b.E} | {b.W}'{(b.S ? "s" : "")}d1))", Math.Max(a.W, b.W), a.S && b.S);
        }
        if (q < 0.935)
        {
            var (a, w, s) = X();
            if (plain) return ($"(^{a})", 1, false);
            if (w > 24) { a = $"8'({a})"; w = 8; }
            var items = Times(Between(1, 4), () =>
            {
                var k = r.Fraction();
                if (k < 0.4) return Const(w);
                if (k < 0.7) return Mask(w, "01??");
                var lo = (int)r.Bits(w); return $"[{w}'d{lo}:{w}'d{Between(lo, (1 << w) - 1)}]";
            });
            return ($"({(s ? "unsigned" : w)}'({a}) inside {{{Join(items)}}})", 1, false);
        }
        if (q < 0.95)
        {
            var (a, w, _) = X();
            if (w > 24) { a = $"8'({a})"; w = 8; }
            var m = maskParams.Where(p => p.W == w).ToList(); var pat = m.Count > 0 && P(0.7) ? r.One(m).Name : Mask(w);
            return ($"({a} {Pick("==?", "!=?")} {pat})", 1, false);
        }
        if (q < 0.953 && On("math")) { var a = X(); return ($"{a.W}'({a.E} ** {Between(0, 4)})", a.W, a.S); }   // Verilator 5.050 calculates a square with the width of its operand
        if (q < 0.965) { var a = X(); return ($"{Pick("$countones", "$countones", "$clog2")}({a.E})", 32, true); }
        if (q < 0.975) { var a = X(); return ($"{Pick("$onehot", "$onehot0")}({a.E})", 1, false); }
        if (q < 0.977)
        {
            var a = Leaf(c, d);
            if (plain || c.Sigs.Any(x => x.T.Param() && a.E == x.Name)) return a;   // W may differ between instances
            casts.Add(a.W); List<string> by = ["", "", .. new[] { 2, 4, 8, 3 }.Where(x => x < a.W).Select(x => x.ToString())];   // Verilator misplaces a source of less than a slice
            return ($"(b{a.W}_t'({{<<{r.One(by)}{{{a.E}}}}}) | 1'd0)", a.W, false);
        }
        if (q < 0.985) return ($"({Bit(d - 1, c)} {Pick("&&", "||")} {Bit(d - 1, c)})", 1, false);
        var fs = c.Funcs.Where(f => f.Out is null).ToList();
        if (fs.Count == 0) return X();
        var fn = r.One(fs);
        foreach (var s in fn.Reads) c.Read[s.Name] = s;
        return ($"{fn.Name}({Join(fn.Args.Select(t => Value(t, d - 2, c)))})", fn.Ret!.W, fn.Ret.Signed);
    }

    /// <summary>An expression for a whole place of type t.</summary>
    string Value(Ty t, int d, Ctx c)
    {
        if (t is Ua or Us)
        {
            var u = t as Ua;
            var same = c.Sigs.Where(s => s.T == t || u is not null && s.T is Ua x && x.N == u.N && x.E.Decl() == u.E.Decl()).ToList();
            if (same.Count > 0 && P(0.6))
            {
                var s = r.One(same); c.Read[s.Name] = s;
                if (P(0.3) && same.Count > 1) { var o = r.One(same); c.Read[o.Name] = o; return $"({Bit(1, c)} ? {s.Name} : {o.Name})"; }
                return s.Name;
            }
            var big = c.Sigs.Where(s => u is not null && s.T is Ua x && x.N > u.N && x.E.Decl() == u.E.Decl()).ToList();
            if (big.Count > 0 && On("bounds"))
            {
                var s = r.One(big); c.Read[s.Name] = s; var x = (Ua)s.T; var k = Between(0, x.N - u!.N);
                return s.Name + (x.Off == 0 && x.Short ? $"[{k}:{k + u.N - 1}]" : x.Part(k + u.N - 1, k));
            }
            if (u is null) return "'{" + Join(((Us)t).Fields.Select(f => $"{f.Name}:{Value(f.Type, d - 1, c)}")) + "}";
            if (u.N > 16 && u.E.HoldsEnum()) { var v = Value(u.E, d - 1, c); return "'{" + Join(Enumerable.Repeat(v, u.N)) + "}"; }
            if (u.N > 16) return "'{default:" + (Zeroed(u.E) ? "'0" : Value(u.E, d - 1, c)) + "}";
            if (P(0.2) && !Zeroed(u.E) && u.E is not Us && (u.E is En || !u.E.HoldsEnum())) return "'{default:" + Value(u.E, d - 1, c) + "}";
            return "'{" + Join(Times(u.N, () => Value(u.E, d - 1, c))) + "}";
        }
        if (t is En e)
        {
            var same = c.Sigs.Where(s => s.T == t).ToList();
            if (same.Count > 0 && P(0.3)) { var x = r.One(same); c.Read[x.Name] = x; return x.Name; }
            return P(0.4) ? r.One(e.Labels).Name : $"{e.Word}'({e.W}'({Expr(d, c).E}))";
        }
        if (t is St st && P(0.35)) return "'{" + Join(st.Fields.Select(f => $"{f.Name}:{Value(f.Type, d - 1, c)}")) + "}";
        return P(0.03) ? Pick("'0", "'1") : Expr(d, c).E;
    }

    // ---- writes
    /// <summary>A place inside name and its type.</summary>
    (string Name, Ty Type) Target(string name, Ty t, Ctx c, double whole = 0.4)
    {
        if (P(whole)) return (name, t);
        if (t is Several s) return Target($"{name}[{s.At(Index(s.N, c, 1))}]", s.E, c, t is Pk ? 0.7 : 0.6);
        if (t is Fielded f) { var (n, x) = r.One(f.Fields); return Target($"{name}.{n}", x, c, 0.7); }
        var v = (Vec)t;
        if (v.W == 1 || v.Word is not null || Ask.IsPart(name)) return (name, t);
        var q = r.Fraction();
        if (q < 0.4) { var hi = r.Below(v.W); var lo = Between(0, hi); return (name + v.Part(hi, lo), new Vec(hi - lo + 1)); }
        if (q < 0.7) return ($"{name}[{v.At(Index(v.W, c, 1))}]", new Vec(1));
        var k = Between(1, Math.Min(v.W, 40));
        return ($"{name}[{v.At(v.W > k ? Index(v.W - k + 1, c, 1) : "0")} +: {k}]", new Vec(k));
    }

    List<string> Assign(List<Sig> tg, string op, Ctx c)
    {
        var s = r.One(tg); var wait = op == "<=" ? delay : "";
        if (tg.Count > 1 && P(0.08))
        {
            var two = r.Some(tg, 2); Sig a = two[0], b = two[1];
            var exposed = (a.Name + b.Name).Contains('.');   // Verilator 5.050 loses values of interface variables that such a store also reads
            if ((!exposed || knownFaults) && a.T.Packed() && b.T.Packed() && a.T is not En && b.T is not En) return [$"{{{a.Name}, {b.Name}}} {op} {wait}{Expr(3, c).E};"];
        }
        var (n, t) = Target(s.Name, s.T, c, wait != "" ? 1 : 0.4);   // Verilator mixes up delayed stores to overlapping parts
        if (op == "=" && t.Number() && P(0.08)) return [$"{n} {Pick("+=", "^=", "|=", "-=", "&=")} {Expr(2, c).E};"];
        if (op == "=" && !t.Packed()) c = c.With(sigs: c.Sigs.Where(x => x.Name != s.Name));   // Verilator writes such an array while it still reads it
        return [$"{n} {op} {wait}{Value(t, Between(1, 4), c)};"];
    }

    List<string> Statements(List<Sig> tg, string op, Ctx c, int d, int? n = null)
    {
        var o = new List<string>();
        for (var left = n ?? Between(1, 3); left > 0; left--) o.AddRange(Statement(tg, op, c, d));
        return o;
    }

    /// <summary>The numbers in the order in which Python goes through a set of them, which decides the order of the labels.</summary>
    static List<int> PythonSet(IEnumerable<int> numbers)
    {
        var table = new int?[8];
        foreach (var v in numbers)
        {
            uint i = (uint)v & 7, more = (uint)v;
            while (table[i] is { } x && x != v) { more >>= 5; i = (i * 5 + 1 + more) & 7; }
            table[i] = v;
        }
        return [.. table.OfType<int>()];
    }

    List<string> Statement(List<Sig> tg, string op, Ctx c, int d)
    {
        var q = r.Fraction();
        if (d <= 0 || q < 0.40) return Assign(tg, op, c);
        List<string> Body() => [.. Statements(tg, op, c, d - 1).In()];
        if (q < 0.62)
        {
            List<string> o = [$"if ({Bit(2, c)}) begin", .. Body(), "end"];
            while (P(0.3)) { o[^1] = $"end else if ({Bit(2, c)}) begin"; o.AddRange(Body()); o.Add("end"); }
            if (P(0.45)) { o[^1] = "end else begin"; o.AddRange(Body()); o.Add("end"); }
            return o;
        }
        if (q < 0.78)
        {
            var (e, w, s) = Expr(2, c);
            if (w > 6 || s) { w = Between(1, 5); e = $"{w}'({e})"; if (s) e = $"unsigned'({e})"; }
            var z = P(0.35); var kw = z ? "casez" : Pick("case", "case", "unique case", "priority case");
            var ins = z && P(0.4) && !four && !plain;
            if (ins) kw = "case";
            List<string> o = [$"{kw} ({e}){(ins ? " inside" : "")}"]; var seen = new HashSet<int>();
            for (var left = Between(1, 5); left > 0; left--)
            {
                List<string> ls;
                if (z)
                {
                    ls = Times(Between(1, 2), () => Mask(w)); var m = maskParams.Where(p => p.W == w).ToList();
                    if (m.Count > 0 && P(0.5)) ls = [r.One(m).Name];
                }
                else
                {
                    var free = PythonSet(PythonSet(Times(Between(1, 3), () => (int)r.Bits(w))).Where(v => !seen.Contains(v))); seen.UnionWith(free);
                    ls = [.. free.Select(v => $"{w}'d{v}")];
                    if (ls.Count == 0) continue;
                }
                o.Add($"  {Join(ls)}: begin"); o.AddRange(Body().In()); o.Add("  end");
            }
            if (P(0.6) || o.Count == 1) { o.Add("  default: begin"); o.AddRange(Body().In()); o.Add("  end"); }
            o.Add("endcase"); return o;
        }
        if (q < 0.93 && style["loops"] > 0.15 && c.Loops.Count < 2)
        {
            var room = 512 / (c.Loops.Count > 0 ? c.Loops[0].N : 1);   // nested loops over large arrays take simulators minutes
            List<int> sizes = [.. tg.Select(s => s.T).OfType<Several>().Select(t => t.N), .. tg.Where(s => s.T is Vec { W: < 40 }).Select(s => s.T.W), 4, 3];
            var n = r.One(sizes.Where(x => x <= Math.Max(room, 4)).ToList()); var v = New("i");
            var each = tg.Where(s => s.T is Several t && Ask.IsName(s.Name) && t.N <= room).ToList();
            if (each.Count > 0 && P(0.3))
            {
                var s = r.One(each); var t = (Several)s.T;
                return [$"foreach ({s.Name}[{v}]) begin", .. Statements(tg, op, c.With(loops: [.. c.Loops, (t.Off != 0 ? $"({v} - {t.Off})" : v, t.N)]), d - 1).In(), "end"];
            }
            var c2 = c.With(loops: [.. c.Loops, (v, n)]);
            if (P(0.15) && !plain)
            {
                var k = r.Fraction();
                var (hd, tl) = k < 0.4 ? ($"while ({v} < {n}) begin", "end") : k < 0.7 ? ($"repeat ({n}) begin", "end") : ("do begin", $"end while ({v} < {n});");
                return ["begin", $"  automatic int {v} = 0;", "  " + hd, .. Statements(tg, op, c2, d - 1).In(4), $"    {v}++;", "  " + tl, "end"];
            }
            List<string> o = [P(0.75) ? $"for (int {v} = 0; {v} < {n}; {v}++) begin" : $"for (int {v} = {n - 1}; {v} >= 0; {v}--) begin", .. Statements(tg, op, c2, d - 1).In()];
            if (P(0.12) && !plain) o.Add($"  if ({Bit(1, c2)}) {Pick("break", "continue")};");
            o.Add("end"); return o;
        }
        if (plain) return Statements(tg, op, c, d - 1);
        return LocalBlock(tg, op, c, d);
    }

    /// <summary>A block with a local variable.</summary>
    List<string> LocalBlock(List<Sig> tg, string op, Ctx c, int d)
    {
        var t = P(0.6) ? NewVec() : PackedType(); var v = New("v");
        List<string> o = ["begin", $"  automatic {t.Decl()} {v} = {Value(t, 2, c)};"];
        var tasks = c.Funcs.Where(f => f.Out is not null).ToList();
        if (tasks.Count > 0 && P(0.6))   // a task or function that writes the local variable
        {
            var f = r.One(tasks); t = f.Out!; var args = Join([.. f.Args.Select(x => Value(x, 2, c)), v]);
            o = ["begin", $"  automatic {t.Decl()} {v} = {Init(t)};", $"  {(f.Ret is null ? "" : "void'(")}{f.Name}({args}){(f.Ret is null ? "" : ")")};"];
        }
        var c2 = c.With(locals: [.. c.Locals, (v, t)]);
        if (P(0.6)) o.AddRange(Statement([new Sig(v, t)], "=", c2, d - 1).In());
        o.AddRange(Statements(tg, op, c2, d - 1).In()); o.Add("end"); return o;
    }
}
