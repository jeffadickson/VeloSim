namespace RandomDesigns;

/// <summary>Arrays whose elements are arrays, of which at least one kind changes its size.</summary>
public sealed partial class Gen
{
    /// <summary>One array of arrays that a clocked block fills, changes and reads, with a start value, and a function with one of its own.</summary>
    List<Sig> Rows(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        Ty t = P(0.6) ? Plain(NewVec()) : PackedType(); var c = Early(sigs); string q = New("q"), v = New("v"), n = New("n"), i = New("i"), et = t.Decl(), of = New("f"); var num = t is Vec;
        string outer = Pick("$", "$", "", "map", "fixed"), inner = outer is "fixed" ? Pick("$", "") : Pick("$", "$", "", "fixed"); int rows = Between(2, 5), columns = Between(2, 4), low = outer == "fixed" && !knownFaults ? 0 : Between(0, 3), room = Between(2, 6);
        // Verilator 5.050 stops with an internal error at fixed rows of elements over 64 bits.
        if (inner == "fixed" && t.W > 64 && !knownFaults) inner = "$";
        // It pops once for each element when a row with a fixed size goes to a variable.
        string At(string kind, int size) => kind switch { "$" => "[$]", "" => "[]", "map" => "[int]", _ => P(0.5) ? $"[{low}:{low + size - 1}]" : $"[{low + size - 1}:{low}]" };
        // It also keeps too many bits of what is calculated in a pattern for a row, and walks fixed arrays of others as if they began at 0.
        string od = At(outer, rows), id = At(inner, columns), all = od + id; Vec small = new(5); var d = c.With(locals: [(v, t)]); List<Sig> made = [];
        Sig Reg(Ty x) { var s = new Sig(New("r"), x, Edges.P); made.Add(s); decl.Add($"{s.Decl()} = {Init(x)};"); return s; }
        string Row(Func<string> value) => inner == "fixed" ? P(0.3) ? $"'{{{columns}{{{value()}}}}}" : $"'{{{Join(Times(columns, value))}}}" : P(0.2) ? $"'{{{Between(2, 4)}{{{value()}}}}}" : $"'{{{Join(Times(Between(0, 3), value))}}}";
        string Whole(Func<string> value) => outer == "map" ? $"'{{{Join(Enumerable.Range(0, Between(1, 3)).Select(k => $"{k * 3}: {Row(value)}"))}}}"
            : P(0.2) ? $"'{{{(outer == "fixed" ? rows : Between(2, 3))}{{{Row(value)}}}}}" : $"'{{{Join(Times(outer == "fixed" ? rows : Between(1, 3), () => Row(value)))}}}";
        var few = Times(3, () => New("e")); string Some() => knownFaults ? Value(t, 1, d) : Pick([v, .. few]); string Bits(string e) => $"$countones({e})";
        // Verilator 5.050 can't build maps of arrays from a pattern.
        var starts = outer != "map" || knownFaults; decl.Add($"{et} {q}{all}{(starts && P(0.7) ? $" = {Whole(() => Init(t))}" : "")};");
        string Pos(string e) => outer == "fixed" ? $"{low} + {e} % {rows}" : outer == "map" ? e : $"{e} % {q}.size()";
        var has = outer switch { "fixed" => "1", "map" => $"{q}.exists({i})", _ => $"{q}.size() > 0" }; string count = outer == "fixed" ? rows.ToString() : outer == "map" ? $"{q}.num()" : $"{q}.size()";
        string Walk(string a, string into) => $"foreach ({a}[a, b]) {into} = ({into} << 1) ^ ({Bits($"{a}[a][b]")} + b);";
        List<string> body = [$"automatic {et} {v} = {Value(t, 2, c)};", .. few.Select(e => $"automatic {et} {e} = {Value(t, 1, c)};"), $"automatic int {n} = 0;", $"automatic int {i} = 32'(unsigned'({Cast(small, Value(small, 2, c))}));"];
        if (outer is "$") body.Add($"if ({Bit(2, c)}) {q}.push_{Pick("back", "front")}({Row(Some)});");
        if (outer is "") body.Add($"if ({q}.size() < {room} && {Bit(2, c)}) {q} = new[{q}.size() + 1]({q});");
        if (outer is "map" && inner != "fixed") body.Add($"if ({Bit(2, c)}) {q}[{i}] = {Row(Some)};");
        if (outer is "map" && inner == "fixed") body.Add($"if ({Bit(2, c)}) {q}[{i}][{low + r.Below(columns)}] = {Some()};");
        for (var left = Between(2, 5); left > 0; left--)
        {
            string u = New("u"), w = New("w"), x = New("w"), at = $"{q}[{Pos(i)}]", j = Pos($"32'(unsigned'({Cast(small, Value(small, 1, d))}))"), when = $"if ({has}) ";
            var there = outer == "map" ? $"{when.TrimEnd()[..^1]} && {q}.exists({j})) " : when; var full = inner == "fixed" ? when : $"if ({has} && {at}.size() > 0) ";
            body.AddRange(Pick("row", "grow", "element", "copy", "swap", "walk", "pop", "whole", "size", "sum", "one", "field") switch
            {
                "row" => [when + $"{at} = {Row(Some)};"],
                "grow" when inner == "$" => [when + $"{at}.push_{Pick("back", "front")}({Some()});"],
                "grow" when inner == "" => [when + $"{at} = new[{at}.size() + 1]({at});"],
                "element" => [full + $"{at}[{(inner == "fixed" ? low + r.Below(columns) : Pick("0", $"{at}.size() - 1"))}] = {Some()};"],
                "copy" => ["begin", $"  automatic {et} {u}{all} = {q};", $"  if ({has}) {u}[{Pos(i)}] = {Row(Some)};", "  " + Walk(u, n), "end"],
                // Verilator 5.050 fails where both sides of an assignment calculate the size of the queue.
                "swap" => [there + "begin", $"  automatic {et} {u}{id} = {at};", $"  automatic int {w} = {Pos(i)};", $"  automatic int {x} = {j};", $"  {q}[{w}] = {q}[{x}];", $"  {q}[{x}] = {u};", "end"],
                "pop" when outer == "$" && (inner != "fixed" || knownFaults) => [when + "begin", $"  automatic {et} {u}{id} = {q}.pop_{Pick("front", "back")}();", $"  foreach ({u}[a]) {n} += {Bits($"{u}[a]")} + a;", "end"],
                "whole" when starts => [$"if ({count} > {Between(1, 3)} && {Bit(2, d)}) {q} = {Whole(Some)};"],
                "size" when inner != "fixed" => [when + $"{n} += {at}.size();"],
                "sum" when num && inner != "fixed" => [when + $"{n} ^= {at}.{Pick("sum", "xor", "or")} with (32'(item));"],
                "field" when t is St { Fields: var fields } => [full + $"{at}[{(inner == "fixed" ? low + r.Below(columns) : "0")}].{fields[^1].Item1} = {Pick([v, .. few])}.{fields[^1].Item1};", full + $"{n} ^= {Bits($"{at}[{(inner == "fixed" ? low : 0)}].{fields[0].Item1}")};"],
                "one" => [full + $"{v} = {at}[{(inner == "fixed" ? low + r.Below(columns) : "0")}];"],
                _ => [Walk(q, n)],
            });
        }
        if (outer == "$") body.Add($"while ({q}.size() > {room}) void'({q}.pop_{Pick("front", "back")}());");
        if (outer == "map") body.Add($"if ({q}.num() > {room}) {q}.delete();");
        if (inner == "$") body.Add($"foreach ({q}[a]) while ({q}[a].size() > {room}) void'({q}[a].pop_front());");
        if (inner == "") body.Add($"foreach ({q}[a]) if ({q}[a].size() > {room}) {q}[a].delete();");
        Sig a = Reg(INT), b = Reg(t); body.AddRange([Walk(q, n), $"{a.Name} <= {n} + {count};", $"{b.Name} <= {v};"]);
        if (starts && P(0.4))
        {
            var z = Reg(INT); Ctx own = new([], locals: [("a", t)]);
            decl.AddRange([$"function automatic int {of}(input {et} a);", .. few.Select(e => $"  {et} {e} = {Value(t, 1, own)};"), $"  {et} l{all} = {Whole(() => knownFaults ? Value(t, 1, own) : Pick(["a", .. few]))};", "  int z = 0;", "  " + Walk("l", "z"), "  return z;", "endfunction"]); body.Add($"{z.Name} <= {of}({v});");
        }
        if (P(0.5))
        {
            // The whole array as an argument. What the function stores reaches the caller unless the argument is an input.
            var z = Reg(INT); var take = New("f"); decl.AddRange([$"function automatic int {take}({Pick("input", "input", "inout", "ref")} {et} l{all}, input {et} v);", "  int z = 0;", "  " + Walk("l", "z"),
                $"  foreach (l[a, b]) if (b == {(inner == "fixed" ? low : 0)}) l[a][b] = v;", "  " + Walk("l", "z"), "  return z;", "endfunction"]);
            body.AddRange([$"{n} = {take}({q}, {v});", $"{z.Name} <= {n};", Walk(q, n), $"{a.Name} <= {n};"]);
        }
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", .. body.In(), "end"]);
        return Known(made, decl, items);
    }
}
