using System.Numerics;

namespace RandomDesigns;

/// <summary>
/// Classes with random fields and constraints. The generator chooses one solution first and writes only rules that it obeys, so
/// randomize() has to succeed, unless a rule is added that contradicts another one. The values differ between simulators. So the design
/// never shows them: it checks every rule itself and prints a line with RULE if one is broken.
/// </summary>
public sealed partial class Gen
{
    /// <summary>A random field and its value in the solution. In the text of a rule, @ stands in front of the names of fields.</summary>
    sealed record Unknown(string Name, int W, bool Signed, BigInteger Raw, string Type)
    {
        public BigInteger Number => Signed && Raw >> (W - 1) != 0 ? Raw - (BigInteger.One << W) : Raw;
        public BigInteger Least => Signed ? -(BigInteger.One << (W - 1)) : 0;
        public BigInteger Most => (BigInteger.One << (Signed ? W - 1 : W)) - 1;
        public string Lit(BigInteger v) => $"{W}'{(Signed ? "s" : "")}h{Hex(v & ((BigInteger.One << W) - 1))}";
    }

    /// <summary>A rule as a constraint, and as an expression or, with Loop in front, a statement that checks it. Check is null if nothing can be checked.</summary>
    sealed record Rule(string Text, string? Check, string Loop = "");

    /// <summary>Constant arrays that rules use as sets, declared in front of the class.</summary>
    readonly List<string> sets = [];

    /// <summary>A condition and its value for the solution.</summary>
    (string Text, bool True) Condition(List<Unknown> all, int depth)
    {
        if (depth > 0 && P(0.3))
        {
            var (a, x) = Condition(all, depth - 1); var (b, y) = Condition(all, depth - 1);
            return Pick(0, 1, 2) switch { 0 => ($"({a} && {b})", x && y), 1 => ($"({a} || {b})", x || y), _ => ($"!{a}", !x) };
        }
        var f = r.One(all); var n = "@" + f.Name; BigInteger full = (BigInteger.One << f.W) - 1;
        (string, bool) Compare(string a, string b, BigInteger x, BigInteger y) => Pick("<", "<=", ">", ">=", "==", "!=") switch
        {
            "<" => ($"({a} < {b})", x < y), "<=" => ($"({a} <= {b})", x <= y), ">" => ($"({a} > {b})", x > y), ">=" => ($"({a} >= {b})", x >= y),
            "==" => ($"({a} == {b})", x == y), _ => ($"({a} != {b})", x != y),
        };
        BigInteger Near(BigInteger v, BigInteger least, BigInteger most) => P(0.4) ? least + r.Bits((int)(most - least + 1).GetBitLength() - 1) : BigInteger.Min(most, BigInteger.Max(least, v + Between(-3, 3)));
        switch (Pick("number", "number", "field", "field", "sum", "part", "inside", "count", "rest", "shift", "choice"))
        {
            case "field":
                var g = r.One(all); var both = f.Signed && g.Signed;   // otherwise both count as unsigned
                return Compare(n, "@" + g.Name, both ? f.Number : f.Raw, both ? g.Number : g.Raw);
            case "sum":
            {
                var h = r.One(all); int w = Math.Max(f.W, h.W) + Pick(0, 0, 1, 4); BigInteger all1 = (BigInteger.One << w) - 1; var op = Pick("+", "-", "&", "|", "^", "*");
                if (op == "*" && f.W + h.W > 18) op = "+";
                var v = op switch { "+" => f.Raw + h.Raw, "-" => f.Raw - h.Raw, "&" => f.Raw & h.Raw, "|" => f.Raw | h.Raw, "^" => f.Raw ^ h.Raw, _ => f.Raw * h.Raw } & all1; var k = P(0.5) ? v : Near(v, 0, all1);
                return Compare($"({n} {op} @{h.Name})", $"{w}'h{Hex(k)}", v, k);
            }
            case "part" when f.W > 2 && f.Type is "" :
            {
                int lo = r.Below(f.W - 1), hi = Between(lo, f.W - 1); BigInteger some = (BigInteger.One << (hi - lo + 1)) - 1, v = (f.Raw >> lo) & some, k = P(0.5) ? v : Near(v, 0, some);
                return Compare($"{n}[{hi}:{lo}]", $"{hi - lo + 1}'h{Hex(k)}", v, k);
            }
            case "inside":
            {
                List<string> of = []; var there = false;
                for (var left = Between(1, 3); left > 0; left--)
                {
                    BigInteger a = Near(f.Number, f.Least, f.Most), b = Near(f.Number, f.Least, f.Most); if (a > b) (a, b) = (b, a);
                    if (f.Type == "" && P(0.2))
                    {
                        var set = New("K"); of.Add(set); there |= a == f.Number || b == f.Number;
                        sets.Add($"{Pick("localparam ", "")}{Declared(f)} {set}[2] = '{{{f.Lit(a)}, {f.Lit(b)}}};");
                    }
                    else if (P(0.4)) { of.Add(f.Lit(a)); there |= a == f.Number; } else { of.Add($"[{f.Lit(a)}:{f.Lit(b)}]"); there |= a <= f.Number && f.Number <= b; }
                }
                return ($"({n} inside {{{Join(of)}}})", there);
            }
            case "count":
                BigInteger ones = 0; for (var i = 0; i < f.W; i++) ones += (f.Raw >> i) & 1;
                return P(0.2) ? ($"$onehot({n})", ones == 1) : Compare($"$countones({n})", Near(ones, 0, f.W) is var c ? c.ToString() : "", ones, c);
            case "rest" when f.W <= 32:
            {
                var by = Between(2, 9); var op = Pick("%", "/"); var w = Math.Max(f.W, 4); var v = op == "%" ? f.Raw % by : f.Raw / by; var k = P(0.5) ? v : Near(v, 0, (BigInteger.One << w) - 1);
                return Compare($"({n} {op} {w}'d{by})", $"{w}'h{Hex(k)}", v, k);
            }
            case "shift":
            {
                var by = Between(1, 4); var left = P(0.5); var v = left ? (f.Raw << by) & full : f.Raw >> by; var k = P(0.5) ? v : Near(v, 0, full);
                return Compare($"({n} {(left ? "<<" : ">>")} {by})", $"{f.W}'h{Hex(k)}", v, k);
            }
            case "choice":
            {
                var (t, x) = Condition(all, 0); BigInteger a = Near(f.Raw, 0, full), b = Near(f.Raw, 0, full);
                return Compare(f.Signed ? $"unsigned'({n})" : n, $"({t} ? {f.W}'h{Hex(a)} : {f.W}'h{Hex(b)})", f.Raw, x ? a : b);
            }
            default:
                var m = Near(f.Number, f.Least, f.Most); return Compare(n, f.Lit(m), f.Number, m);
        }
    }

    /// <summary>A condition that the solution fulfills.</summary>
    string True(List<Unknown> all, int depth) { var (t, x) = Condition(all, depth); return x ? t : $"(!{t})"; }

    Rule NewRule(List<Unknown> all)
    {
        var kind = Pick("plain", "plain", "plain", "implies", "if", "dist", "unique", "soft", "order", "equal");
        switch (kind)
        {
            case "implies": { var (c, x) = Condition(all, 1); var t = x ? True(all, 1) : Condition(all, 1).Text; return new($"{c} -> {t};", $"!{c} || {t}"); }
            case "if":
            {
                var (c, x) = Condition(all, 1); string a = x ? True(all, 1) : Condition(all, 1).Text, b = x ? Condition(all, 1).Text : True(all, 1);
                return P(0.3) ? new($"if ({c}) {{ {a}; }}", $"!{c} || {a}") : new($"if ({c}) {{ {a}; }} else {{ {b}; }}", $"({c} ? {a} : {b})");
            }
            case "dist":
            {
                var f = r.One(all); List<string> of = [], good = []; var place = Between(0, 2);
                for (var i = 0; i < 3; i++)
                {
                    BigInteger a = f.Least + r.Bits(f.W), b = f.Least + r.Bits(f.W); if (a > b) (a, b) = (b, a); if (i == place) (a, b) = P(0.5) ? (f.Number, f.Number) : (a < f.Number ? a : f.Number, b > f.Number ? b : f.Number);
                    var weight = i == place ? Between(1, 5) : Between(0, 5); var item = a == b || i != place && P(0.4) ? f.Lit(a) : $"[{f.Lit(a)}:{f.Lit(b)}]";
                    of.Add($"{item} {(item[0] == '[' ? Pick(":=", ":/") : Pick(":=", ":/"))} {weight}"); if (weight > 0) good.Add(item);
                }
                return new($"@{f.Name} dist {{{Join(of)}}};", $"(@{f.Name} inside {{{Join(good)}}})");
            }
            case "unique":
            {
                var f = r.One(all); var same = all.Where(x => x.W == f.W && x.Signed == f.Signed && x.Type == f.Type).DistinctBy(x => x.Raw).Take(4).ToList(); if (same.Count < 2) goto default;
                List<string> pairs = []; for (var i = 0; i < same.Count; i++) for (var j = 0; j < i; j++) pairs.Add($"@{same[i].Name} != @{same[j].Name}");
                return new($"unique {{{Join(same.Select(x => "@" + x.Name))}}};", $"({string.Join(" && ", pairs)})");
            }
            case "soft": return new($"soft {Condition(all, 1).Text};", null);
            case "order" when all.Count > 1: { var two = r.Some(all, 2); if (all.IndexOf(two[0]) > all.IndexOf(two[1])) two.Reverse(); return new($"solve @{two[0].Name} before @{two[1].Name};", null); }
            case "equal": { var f = r.One(all); return P(0.4) ? new($"@{f.Name} == {f.Lit(f.Number)};", $"(@{f.Name} == {f.Lit(f.Number)})") : new($"@{f.Name} >= {f.Lit(f.Number)};", $"(@{f.Name} >= {f.Lit(f.Number)})"); }
            default: { var t = True(all, 2); return new(t + ";", t); }
        }
    }

    Unknown NewFree()
    {
        if (enums.Count > 0 && P(0.15)) { var e = r.One(enums); return new(New("f"), e.W, e.Signed, r.One(e.Labels).Value & ((BigInteger.One << e.W) - 1), e.Decl()); }
        int w = Pick(1, 2, 3, 4, 5, 7, 8, 8, 12, 16, 16, 24, 31, 32, 32, 33, 48, 64, 70); return new(New("f"), w, P(0.3), r.Bits(w) & (P(0.3) ? 15 : (BigInteger.One << w) - 1), "");
    }

    static string Declared(Unknown f) => f.Type != "" ? f.Type : $"{(f.W % 2 == 0 ? "bit" : "logic")} {(f.Signed ? "signed " : "")}{(f.W == 1 ? "" : $"[{f.W - 1}:0]")}".TrimEnd();

    /// <summary>A class that is made random at clock edges, or variables of a block with std::randomize. The result is a register that counts broken rules.</summary>
    List<Sig> Constraints(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); var bad = new Sig(New("r"), INT, Edges.P); string left = New("n"), ok = New("ok"), wrong = New("w"); List<string> body = [];
        string Of(string rule, string prefix) => rule.Replace("@", prefix);
        List<string> Checks(IEnumerable<Rule> rules, string prefix, int from) => [.. rules.Where(x => x.Check != null).Select((x, i) => $"{Of(x.Loop, prefix)}if (!({Of(x.Check!, prefix)})) {wrong} |= {1 << ((i + from) % 24)};")];
        var labels = (Unknown f, string prefix) => f.Type == "" ? "" : $"if (!({prefix}{f.Name} inside {{{Join(enums.First(e => e.Decl() == f.Type).Labels.Select(l => l.Name))}}})) {wrong} |= {1 << 24};";
        decl.Add($"{bad.Decl()} = 0;"); decl.Add($"int {left} = 0;"); var front = decl.Count; sets.Clear();
        if (P(0.25))
        {
            var few = Times(Between(1, 3), NewFree); var rules = Times(Between(1, 3), () => NewRule(few)).Where(x => x.Check != null).ToList();
            body.AddRange([.. few.Select(f => $"automatic {Declared(f)} {f.Name};"), $"automatic int {ok}, {wrong} = 0;",
                $"{ok} = std::randomize({Join(few.Select(f => f.Name))}){(rules.Count == 0 ? "" : $" with {{ {string.Join(" ", rules.Select(x => Of(x.Text, "")))} }}")};", $"if ({ok} != 1) {wrong} |= {1 << 30};",
                .. Checks(rules, "", 0), .. few.Select(f => labels(f, "")).Where(x => x != "")]);
        }
        else
        {
            string name = New("cr"), h = New("o"), state = New("s"), many = New("a"), off = New("c"), old = New("p"); var free = Times(Between(1, 5), NewFree); List<Rule> own = [], more = []; List<string> o = [], late = [];
            // An array: the solution has only small numbers that rise, so that rules about all elements are easy to write.
            var kind = P(0.4) ? Pick("fixed", "[]", "$") : ""; int n = Between(2, 5), aw = Pick(4, 6, 8, 16), step = Between(1, 2);
            var parent = P(0.35) ? New("cr") : "";
            // A variable that isn't random gets a signal's value in such a way that the solution stays one.
            var held = r.One(free); var use = P(0.5) && held.Type == ""; var above = P(0.5) && use; var mask = held.Lit(held.Number);
            own.AddRange(Times(Between(0, 4), () => NewRule(free)));
            if (use) own.Add(above ? new($"@{held.Name} <= @{state};", $"(@{held.Name} <= @{state})") : new($"@{held.Name} >= @{state};", $"(@{held.Name} >= @{state})"));
            if (use && held.Signed) { own.RemoveAt(own.Count - 1); own.Add(new($"@{held.Name} != @{state};", $"(@{held.Name} != @{state})")); }
            if (kind != "")
            {
                if (kind != "fixed") own.Add(P(0.5) ? new($"@{many}.size() == {n};", $"(@{many}.size() == {n})") : new($"@{many}.size() inside {{[{n - 1}:{n + 2}]}};", $"(@{many}.size() inside {{[{n - 1}:{n + 2}]}})"));
                foreach (var _ in Enumerable.Range(0, Between(1, 2)))
                    own.Add(Pick("range", "rise", "index", "sum", "unique") switch
                    {
                        "range" => new($"foreach (@{many}[i]) @{many}[i] inside {{[{aw}'d0:{aw}'d14]}};", $"@{many}[i] <= 14", $"foreach (@{many}[i]) "),
                        "rise" => new($"foreach (@{many}[i]) if (i > 0) @{many}[i] > @{many}[i-1];", $"i == 0 || @{many}[i] > @{many}[i-1]", $"foreach (@{many}[i]) "),
                        "index" => new($"foreach (@{many}[i]) @{many}[i] >= i;", $"@{many}[i] >= i", $"foreach (@{many}[i]) "),
                        "sum" => new($"@{many}.sum() with (int'(item)) <= 60;", $"(@{many}.sum() with (int'(item)) <= 60)"),
                        _ => new($"unique {{@{many}}};", $"i == j || @{many}[i] != @{many}[j]", $"foreach (@{many}[i]) foreach (@{many}[j]) "),
                    });
            }
            string Block(string title, IEnumerable<Rule> rules) => $"  constraint {title} {{ {string.Join(" ", rules.Select(x => Of(x.Text, "")))} }}";
            string cyc = P(0.2) ? New("y") : "", b1 = New("c"), b2 = New("c"); var cut = parent == "" ? 0 : Between(0, free.Count - 1);
            if (parent != "")
            {
                // Its rule must be gone, because the derived class has a constraint of that name.
                var inner = Times(Between(0, 2), () => cut > 0 ? NewRule(free[..cut]) : null).OfType<Rule>().ToList();
                o.AddRange([$"class {parent};", .. free[..cut].Select(f => $"  rand {Declared(f)} {f.Name};"), $"  rand bit [3:0] {b1}x;", $"  constraint {b1} {{ {b1}x > 9; {b1}x < 4; }}"]);
                if (inner.Count > 0) o.Add(Block(New("c"), inner));
                o.Add("endclass"); late.AddRange(Checks(inner, h + ".", 16));
            }
            int blocks = Between(0, own.Count);
            o.AddRange([$"class {name}{(parent == "" ? "" : $" extends {parent}")};", .. free[cut..].Select(f => $"  rand {Declared(f)} {f.Name};"), $"  {Declared(held)} {state};", "  int first = 0, last = 0;"]);
            if (cyc != "") o.Add($"  randc bit [2:0] {cyc};");
            if (kind != "") o.Add($"  rand bit [{aw - 1}:0] {many}{(kind == "fixed" ? $"[{n}]" : kind == "$" ? "[$]" : "[]")};");
            if (blocks > 0 || parent != "") o.Add(Block(b1, own[..blocks]));
            if (blocks < own.Count) o.Add(Block(b2, own[blocks..]));
            var never = P(0.35); if (never) o.Add($"  constraint {off} {{ {free[^1].Name} == {free[^1].Lit(free[^1].Number)}; {free[^1].Name} != {free[^1].Lit(free[^1].Number)}; }}");
            var hooks = P(0.4); if (hooks) o.AddRange(["  function void pre_randomize();", "    first++;", "  endfunction", "  function void post_randomize();", "    last++;", "  endfunction"]);
            o.Add("endclass"); decl.AddRange(o); decl.Add($"{name} {h} = new;");
            if (never) items.Add([$"initial {h}.{off}.constraint_mode(0);"]);
            more.AddRange(Times(P(0.5) ? Between(1, 2) : 0, () => NewRule(free)));
            var none = P(0.2) ? free.Find(f => f.Type == "") : null;   // gets a rule that nothing can fulfill
            var still = none == null && P(0.25) ? r.One(free) : null; List<string> with = [.. more.Select(x => Of(x.Text, ""))];
            if (none != null) with.Add(Pick($"{none.Name} == {none.Lit(none.Number)}; {none.Name} != {none.Lit(none.Number)};", $"{none.Name} > {none.Lit(none.Number)}; {none.Name} <= {none.Lit(none.Number)};"));
            body.Add($"automatic int {ok}, {wrong} = 0;");
            if (none != null) body.AddRange(free.Select(f => $"automatic {Declared(f)} {old}{f.Name} = {h}.{f.Name};"));
            var given = $"{held.W}'({Value(new Vec(held.W), 1, c)})";
            var kept = use && held.Signed ? $"~{mask}" : above ? $"{given} | {mask}" : $"{given} & {mask}";
            body.Add($"{h}.{state} = {(held.Type != "" ? $"{held.Type}'({kept})" : kept)};");
            if (still != null) body.AddRange([$"{h}.{still.Name} = {(still.Type != "" ? $"{still.Type}'({still.Lit(still.Number)})" : still.Lit(still.Number))};", $"{h}.{still.Name}.rand_mode(0);"]);
            body.Add($"{ok} = {h}.randomize(){(with.Count == 0 ? "" : $" with {{ {string.Join(" ", with)} }}")};");
            if (none != null)
            {
                body.Add($"if ({ok} != 0) {wrong} |= {1 << 29};"); body.AddRange(free.Select(f => $"if ({h}.{f.Name} != {old}{f.Name}) {wrong} |= {1 << 28};"));
                if (hooks) body.Add($"if ({h}.last != 0 || {h}.first != {left} + 1) {wrong} |= {1 << 27};");
            }
            else
            {
                body.Add($"if ({ok} != 1) {wrong} |= {1 << 30};"); body.AddRange([.. Checks(own, h + ".", 0), .. Checks(more, h + ".", 20), .. late, .. free.Select(f => labels(f, h + ".")).Where(x => x != "")]);
                if (hooks) body.Add($"if ({h}.last != {left} + 1 || {h}.first != {left} + 1) {wrong} |= {1 << 27};");
                if (still != null) body.Add($"if ({h}.{still.Name} != {still.Lit(still.Number)}) {wrong} |= {1 << 26};");
                if (cyc != "")
                {
                    var seen = New("m"); decl.Add($"logic [7:0] {seen} = 0;");
                    body.AddRange([$"if ({seen}[{h}.{cyc}]) {wrong} |= {1 << 25};", $"{seen}[{h}.{cyc}] = 1;", $"if ({seen} == 8'hff) {seen} = 0;"]);
                }
            }
        }
        decl.InsertRange(front, sets);
        items.Add([$"always @(posedge clk) if ({left} < 16) begin", .. body.In(), $"  if ({wrong} != 0) $display(\"RULE {left} %h\", {wrong});", $"  {bad.Name} <= {bad.Name} + {wrong};", $"  {left} = {left} + 1;", "end"]);
        return [bad];
    }
}
