namespace RandomDesigns;

/// <summary>
/// Nets with several drivers, pulls, strengths and floating bits, and the gates and primitives of the language. The design works out from
/// the enables of the drivers what a net must be, compares the net with that at each clock edge, and prints a line with RULE if they differ.
/// No bit gets different values of the same strength, because that is an x, which two-state models can't hold.
/// </summary>
public sealed partial class Gen
{
    /// <summary>What drives a net: the bits it drives and their values, both as wide as the net, and its strength for a 0 and a 1.</summary>
    sealed record Driver(string On, string Data, int S0, int S1);

    static readonly Dictionary<int, string> Strengths = new() { [7] = "supply", [6] = "strong", [5] = "pull", [3] = "weak", [0] = "highz" };

    List<Sig> Nets(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var w = P(0.12) ? 1 : Math.Max(2, Width()); var t = new Vec(w); if (w > 1) { t.Off = Pick(0, 0, 0, 2, 5); t.Asc = P(0.3); }
        string n = New("n"), sel = New("sel"); var c = new Ctx(sigs.Where(Free)); var kind = Pick("tri", "wire", "wire", "tri0", "tri1", "wor", "trior", "wand", "triand"); var wired = kind.EndsWith("or") || kind.EndsWith("and");
        var levels = !wired && P(0.45); var easy = !knownFaults && P(0.7);   // without what Verilator 5.050 refuses
        var count = Between(1, 5); var sw = Between(1, 3); List<Driver> all = [];
        decl.Add($"{kind} {(w == 1 ? "" : t.Bounds(w) + " ")}{n};"); decl.Add($"logic [{sw - 1}:0] {sel};"); items.Add([$"assign {sel} = {Value(new Vec(sw), 2, c)};"]);
        int Index(int b) => t.Off + (t.Asc ? w - 1 - b : b);   // the declared index of bit b, counted from the right
        string Each(int lo, string i) => t.Asc ? $"{Index(lo)} - {i}" : Index(lo) > 0 ? $"{i} + {Index(lo)}" : i;
        string At(int hi, int lo) => hi - lo + 1 == w ? n : hi == lo ? $"{n}[{Index(lo)}]" : $"{n}[{Index(hi)}:{Index(lo)}]";
        string Placed(string v, int hi, int lo) => hi - lo + 1 == w ? v : $"{w}'({v}) << {lo}";
        string Wire(int width, string value) { var x = New("w"); decl.Add($"logic [{width - 1}:0] {x};"); items.Add([$"assign {x} = {value};"]); return x; }
        if (kind == "tri0") all.Add(new("'1", "'0", 5, 0)); if (kind == "tri1") all.Add(new("'1", "'1", 0, 5));

        List<string> taken = [];   // enables of earlier drivers, where only one may be on
        for (var i = 0; i < count; i++)
        {
            int hi = w - 1, lo = 0, s0 = 6, s1 = 6; if (w > 1 && P(0.4) && !(levels && easy)) { hi = r.Below(w); lo = Between(0, hi); }
            var dw = hi - lo + 1; var own = false;
            if (levels) for (var tries = 0; tries < 40 && !own; tries++)
            {
                (s0, s1) = (Pick(7, 6, 5, 3, 0), Pick(7, 6, 5, 3, 0)); if (easy) (s0, s1) = (Math.Max(s0, 3), Math.Max(s0, 3));   // others are refused by Verilator 5.050
                own = s0 + s1 > 0 && all.All(a => (a.S0 != s1 || s1 == 0) && (a.S1 != s0 || s0 == 0));
            }
            if (levels && !own) break;
            string strength = s0 == 6 && s1 == 6 ? P(0.2) && !(easy && dw < w) ? "(strong0, strong1) " : "" : P(0.5) ? $"({Strengths[s0]}0, {Strengths[s1]}1) " : $"({Strengths[s1]}1, {Strengths[s0]}0) ";
            var free = levels || wired; var data = Wire(dw, Value(new Vec(dw), 2, c)); var at = At(hi, lo);
            // One enable for all bits, or one for each.
            var bitwise = P(0.4); string one = "", en;
            if (!bitwise) { one = Wire(1, free ? Bit(2, c) : $"{sel} == {i % (1 << sw)}" + (i >= 1 << sw ? " && 0" : "")); en = $"{{{dw}{{{one}}}}}"; }
            else en = Wire(dw, free ? Value(new Vec(dw), 2, c) : $"{Value(new Vec(dw), 2, c)} & {{{dw}{{{sel} == {i % (1 << sw)}}}}}" + (i >= 1 << sw ? " & '0" : ""));
            var form = r.One<string>([.. bitwise ? ["gates", "gates", "loop"] : new[] { "assign", "assign", "assign", "pad", "pads", "gates" }, .. dw > 1 && !(wired && easy) ? new[] { "halves" } : [], .. dw == 1 ? new[] { "gate", "gate" } : [], .. levels ? new[] { "always" } : new[] { "nested" }]);
            if (plain && form is "gates" or "nested") form = bitwise ? "loop" : "assign";
            if (s0 == 0 || s1 == 0) if (form is "gates" or "gate" or "pads") form = bitwise ? "loop" : "assign";   // allowed, but Verilator 5.050 leaves out half of the strength
            var not = P(0.3); string gate = Pick("bufif1", "bufif0", "notif1", "notif0"), g = New("g"), i0 = New("i"), low = gate.StartsWith("not") ? "~" : "";
            string z = Pick("'z", $"{dw}'bz", $"{{{dw}{{1'bz}}}}");
            switch (form)
            {
                case "assign": items.Add([$"assign {strength}{at} = {(not ? $"!{one} ? {z} : {data}" : $"{one} ? {data} : {z}")};"]); break;
                case "nested": var c2 = Wire(1, Bit(1, c)); if (bitwise) goto default; items.Add([$"assign {at} = {one} ? {c2} ? {data} : ~{data} : {z};"]); data = $"({c2} ? {data} : ~{data})"; break;
                case "always": en = $"{{{dw}{{1'b1}}}}"; items.Add([$"assign {strength}{at} = {data};"]); break;
                case "gate": items.Add([$"{gate} {strength}{(P(0.5) ? g + " " : "")}({at}, {low}{data}, {(gate.EndsWith('0') ? "~" : "")}{en});"]); break;
                case "gates": items.Add([$"{gate} {strength}{g}[{dw - 1}:0] ({at}, {low}{data}, {(gate.EndsWith('0') ? "~" : "")}{en});"]); break;
                case "halves":
                    var k = Between(1, dw - 1); string a = Wire(2, bitwise ? $"{{&{en}, |{en}}}" : free ? Value(new Vec(2), 2, c) : $"{{2{{{one}}}}} & {Value(new Vec(2), 2, c)}");
                    items.Add([$"assign {strength}{at} = {{{a}[1] ? {data}[{dw - 1}:{k}] : {dw - k}'bz, {a}[0] ? {data}[{k - 1}:0] : {k}'bz}};"]); en = $"{{{{{dw - k}{{{a}[1]}}}}, {{{k}{{{a}[0]}}}}}}";
                    break;
                case "pad" or "pads":
                    Pad(form == "pads" && dw > 1, strength);
                    items.Add([$"pad{(form == "pads" && dw > 1 ? "s" : "")}{StrengthId(strength)} #({dw}) {New("u")} ({(P(0.5) ? $".io({at}), .en({one}), .d({data})" : $"{at}, {one}, {data}")});"]); break;
                default:
                    items.Add([$"for (genvar {i0} = 0; {i0} < {dw}; {i0}++) begin : {g}", $"  assign {strength}{(w == 1 ? n : $"{n}[{Each(lo, i0)}]")} = {en}[{i0}] ? {data}[{i0}] : 1'bz;", "end"]);
                    if (!bitwise) { var e = Wire(dw, en); items[^1][1] = items[^1][1].Replace(en + "[", e + "["); }
                    break;
            }
            all.Add(new(Placed(en, hi, lo), Placed(data, hi, lo), s0, s1));
        }
        if (!levels && P(0.35) && kind is not ("tri0" or "tri1"))
        {
            // For Verilator 5.050 a net with a pulldown that nothing else drives floats, as `net === 1'bz` shows.
            var up = P(0.5) || !knownFaults; var lo = w == 1 || P(0.5) ? 0 : r.Below(w); var g = up ? "pullup" : "pulldown"; var one = lo > 0 || w == 1; if (plain && !one) (one, lo) = (true, 0);
            items.Add([one ? $"{g} ({At(lo, lo)});" : $"{g} {New("g")}[{w - 1}:0] ({n});"]); var on = one ? $"{w}'(1) << {lo}" : "'1"; all.Add(new(on, up ? on : "'0", up ? 0 : 5, up ? 5 : 0));
        }

        // The value, from the weakest strength to the strongest.
        string v = New("v"), d = New("d"), one1 = New("a"), zero = New("a"), e1 = New("a"), x1 = New("a"); decl.Add($"logic [{w - 1}:0] {v}, {d}, {one1}, {zero}, {e1}, {x1};");
        List<string> body = [$"{v} = '0;", $"{d} = '0;"];
        foreach (var level in new[] { 3, 5, 6, 7 })
        {
            var here = all.Where(a => a.S0 == level || a.S1 == level).ToList(); if (here.Count == 0) continue;
            body.AddRange([$"{one1} = '0;", $"{zero} = '0;"]);
            foreach (var a in here)
            {
                body.AddRange([$"{e1} = {a.On};", $"{x1} = {a.Data};"]);
                if (a.S1 == level) body.Add($"{one1} |= {e1} & {x1};"); if (a.S0 == level) body.Add($"{zero} |= {e1} & ~{x1};");
            }
            body.Add(kind.EndsWith("or") ? $"{v} = ({v} & ~{zero}) | {one1};" : $"{v} = ({v} | {one1}) & ~{zero};"); body.Add($"{d} |= {one1} | {zero};");
        }
        items.Add(["always_comb begin", .. body.In(), "end"]);

        // Floating bits are only compared with z, never used. For Verilator 5.050 each 0 floats in a wire that is only a copy.
        var from = n; if (P(0.3) && knownFaults) { from = New("n"); decl.Add($"wire {(w == 1 ? "" : t.Bounds(w) + " ")}{from};"); items.Add([$"assign {from} = {n};"]); }
        Sig y = new(New("y"), new Vec(w, P(0.3)), c.Sources()), f = new(New("f"), new Vec(w), c.Sources()); decl.AddRange([$"{y.Decl()};", $"{f.Decl()};"]);
        items.Add([$"assign {y.Name} = {from} & {d};"]); var j = New("i"); var bit = w == 1 ? from : $"{from}[{Each(0, j)}]"; var whole = "";
        if (kind == "tri0" && !knownFaults) items.Add([$"assign {f.Name} = '0;"]);   // always driven. For Verilator 5.050 its bits float
        else if (w == 1) items.Add([$"assign {f.Name} = {from} === 1'bz;"]);
        else if (P(0.5)) items.Add([$"always_comb for (int {j} = 0; {j} < {w}; {j}++) {f.Name}[{j}] = {bit} === 1'bz;"]);
        else items.Add([$"for (genvar {j} = 0; {j} < {w}; {j}++) begin : {New("g")}", $"  assign {f.Name}[{j}] = {(P(0.5) ? $"{bit} === 1'bz" : $"!({bit} !== 1'bz)")};", "end"]);
        List<Sig> made = [y, f];
        if (P(0.5))
        {
            var q = new Sig(New("f"), new Vec(1), c.Sources()); decl.Add($"{q.Decl()};"); made.Add(q); whole = $" || {q.Name} !== ({d} == '0)";
            if (!easy && P(0.7)) { Peek(); items.Add([$"peek #({w}) {New("u")} ({from}, {q.Name});"]); } else items.Add([$"assign {q.Name} = {from} === {Pick("'z", $"{w}'bz", $"{{{w}{{1'bz}}}}")};"]);
        }
        var k0 = New("n"); decl.Add($"int {k0} = 0;");
        items.Add(["always @(posedge clk) begin", $"  if ({k0} > 0 && {k0} < 200 && ({y.Name} !== ({v} & {d}) || {f.Name} !== ~{d}{whole})) begin", $"    $display(\"RULE {n} %h %h %h %h\", {y.Name}, {v} & {d}, {f.Name}, ~{d}); {k0} <= 200;", "  end", $"  else if ({k0} < 200) {k0} <= {k0} + 1;", "end"]);
        return made;
    }

    static string StrengthId(string s) => string.Concat(s.Where(char.IsLetterOrDigit));

    /// <summary>A module that drives its port, or two of them that drive halves of it.</summary>
    void Pad(bool two, string strength)
    {
        var id = StrengthId(strength);
        void Add(string name, params string[] lines) { if (!modules.Any(m => m[0].StartsWith($"module {name} "))) modules.Insert(0, [$"module {name} #(parameter int N = 1) (inout wire [N-1:0] io, input logic en, input logic [N-1:0] d);", .. lines.In(), "endmodule"]); }
        if (two) Add("pads" + id, $"pad{id} #(N / 2) a (.io(io[N/2-1:0]), .en, .d(d[N/2-1:0]));", $"pad{id} #(N - N / 2) b (.io(io[N-1:N/2]), .en, .d(d[N-1:N/2]));");
        Add("pad" + id, $"assign {strength}io = en ? d : 'z;");
    }

    void Peek()
    {
        if (!modules.Any(m => m[0].StartsWith("module peek "))) modules.Insert(0, ["module peek #(parameter int N = 1) (input wire [N-1:0] i, output logic z);", "  assign z = i === 'z;", "endmodule"]);
    }

    /// <summary>One signal whose bits come from gates and combinational primitives with tables.</summary>
    List<Sig> Gates(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = new Ctx(sigs); var w = Between(2, 12); int k = Between(1, 6); string y = New("y"), a = New("w"), g = New("g");
        decl.Add($"wire [{w - 1}:0] {y};"); decl.Add($"logic [{k + 7}:0] {a};"); items.Add([$"assign {a} = {Value(new Vec(k + 8), 3, c)};"]);
        string In() => $"{(P(0.15) ? "~" : "")}{a}[{r.Below(k + 8)}]";
        for (var i = 0; i < w;)
        {
            var left = w - i; var kind = Pick("and", "nand", "or", "nor", "xor", "xnor", "buf", "not", "table", "table", "table"); var name = P(0.5) ? $" {New("g")}" : "";
            if (kind == "table") { var m = Between(1, 5); items.Add([$"{Table(m)}{name} ({y}[{i}], {Join(Times(m, In))});"]); i++; continue; }
            if (left > 1 && P(0.3) && !plain)
            {
                var n = Between(2, left); string V() => P(0.3) ? In() : $"{n}'({Value(new Vec(n), 1, c)})";   // a scalar goes to every gate
                items.Add([$"{kind} {New("g")}[{n - 1}:0] ({y}[{i + n - 1}:{i}], {Join(Times(kind is "buf" or "not" ? 1 : Between(1, 4), V))});"]); i += n; continue;
            }
            if (kind is "buf" or "not") { var n = Between(1, Math.Min(3, left)); items.Add([$"{kind}{name} ({Join(Enumerable.Range(i, n).Select(b => $"{y}[{b}]"))}, {In()});"]); i += n; continue; }
            items.Add([$"{kind}{name} ({y}[{i}], {Join(Times(Between(2, 6), In))});"]); i++;
        }
        var s = new Sig(y, new Vec(w), c.Sources()); return [s];
    }

    /// <summary>Rows that together cover all values of m inputs once.</summary>
    IEnumerable<string[]> Rows(int m)
    {
        List<string[]> todo = [[.. Enumerable.Repeat("?", m)]];
        while (todo.Count > 0)
        {
            var row = todo[^1]; todo.RemoveAt(todo.Count - 1); List<int> open = [.. Enumerable.Range(0, m).Where(i => row[i] == "?")];
            if (open.Count == 0 || P(0.2)) { yield return [.. row.Select(x => x == "?" && P(0.3) ? "b" : x)]; continue; }
            var at = r.One(open); foreach (var v in new[] { "0", "1" }) { string[] next = [.. row]; next[at] = v; todo.Add(next); }
        }
    }

    string Table(int m)
    {
        var name = New("udp"); var ins = Enumerable.Range(0, m).Select(i => $"i{i}").ToList(); List<string> rows = [.. Rows(m).Select(x => $"    {string.Join(" ", x)} : {Pick("0", "1")};")];
        modules.Insert(0, P(0.5) ? [$"primitive {name} (output o, input {Join(ins)});", "  table", .. rows, "  endtable", "endprimitive"]
            : [$"primitive {name} (o, {Join(ins)});", "  output o;", $"  input {Join(ins)};", "  table", .. rows, "  endtable", "endprimitive"]);
        return name;
    }

    /// <summary>A primitive that stores a bit, at an edge of the clock or while it has a level.</summary>
    Sig Stored(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var name = New("udp"); int m = Between(1, 3); bool rising = P(0.5), edge = P(0.6); var now = rising ? Edges.p : Edges.n;
        var c = new Ctx(sigs.Where(x => edge ? (x.Src & now) == 0 : Free(x))); var ins = Enumerable.Range(0, m).Select(i => $"i{i}").ToList(); List<string> rows = [];
        string on = edge ? rising ? Pick("r", "(01)") : Pick("f", "(10)") : rising ? "1" : "0", any = string.Join(" ", ins.Select(_ => "?"));
        // The clock is x for a moment in four-state models.
        string[] off = !edge ? [rising ? "0" : "1", "x"] : rising ? [Pick("f", "(10)"), "(x0)", "(x1)", "(0x)", "(1x)"] : [Pick("r", "(01)"), "(x0)", "(x1)", "(0x)", "(1x)"];
        // Verilator 5.050 gives a wrong output when an edge turns 0 to 1 and 1 to 0 for the same inputs, so rows for one state lead to one value only.
        var only = Pick("0", "1");
        foreach (var row in Rows(m + 1)) rows.Add($"{on} {string.Join(" ", row[..^1])} : {row[^1]} : {(row[^1] is not ("0" or "1") || edge && knownFaults ? Pick("0", "1", "-") : Pick(edge ? only : row[^1], "-"))};");
        rows.AddRange(off.Select(x => $"{x} {any} : ? : -;"));
        if (edge) for (var i = 0; i < m; i++) rows.Add($"? {string.Join(" ", ins.Select((_, j) => j == i ? "*" : "?"))} : ? : -;");
        r.Shuffle(rows); var first = Pick("0", "1");
        modules.Insert(0, [$"primitive {name} (q, c, {Join(ins)});", "  output q;", "  reg q;", $"  input c, {Join(ins)};", $"  initial q = 1'b{first};", "  table", .. rows.Select(x => "    " + x), "  endtable", "endprimitive"]);
        var s = new Sig(New("l"), new Vec(1), (rising ? Edges.P : Edges.N) | now); decl.Add($"wire {s.Name};"); var a = New("w"); decl.Add($"logic [{m - 1}:0] {a};"); items.Add([$"assign {a} = {Value(new Vec(m), 2, c)};"]);
        items.Add([$"{name} {New("g")} ({s.Name}, clk, {Join(ins.Select((_, i) => $"{a}[{i}]"))});"]);
        return s;
    }
}
