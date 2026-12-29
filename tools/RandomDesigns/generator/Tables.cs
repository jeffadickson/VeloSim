namespace RandomDesigns;

/// <summary>Constant arrays of numbers, texts, reals and enumerations: read by an index, as a whole, in generate blocks and as module parameters.</summary>
public sealed partial class Gen
{
    List<Sig> Tables(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); string n = New("n"), en = New("te"), of = New("tm"); List<(string Name, string Type, int[] Sizes, bool Down)> tables = [];
        string[] labels = [New("L"), New("L"), New("L"), New("L")]; List<string> body = [], head = [];
        string Fold(string e) => $"{n} = {{{n}[30:0], {n}[31]}} ^ int'({e});";
        string Index(int size) => size switch { 2 => $"int'({{1'({Value(new Vec(1), 1, c)})}})", 4 => $"int'({{2'({Value(new Vec(2), 1, c)})}})", _ => $"int'({{8'({Value(new Vec(8), 1, c)})}}) % {size}" };
        string Element(string type) => type switch
        {
            "string" => $"\"{new string([.. Times(Between(1, 7), () => r.One("abcdxyzABC0123_-+."))])}\"",
            "real" => Pick($"{Between(-9, 9)}.5", $"{Between(-20, 20)}", "0.25", "-1.75"),
            "int" => Pick($"{Between(-99, 99)}", $"32'h{(r.Below(1 << 16) << 15) + r.Below(1 << 15):x}"),
            _ when type == en => r.One(labels),
            _ => $"{type.Split('[')[1].Split(':')[0]}'h{r.Below(1 << 7):x}",
        };
        string List(string type, IEnumerable<int> sizes) => !sizes.Any() ? Element(type)
            : P(0.1) && sizes.Count() == 1 ? $"'{{default: {Element(type)}}}" : P(0.1) ? $"'{{{sizes.First()}{{{List(type, sizes.Skip(1))}}}}}" : $"'{{{Join(Times(sizes.First(), () => List(type, sizes.Skip(1))))}}}";
        // The number that an element stands for.
        string Number(string type, string e) => type switch { "string" => $"{e}.len() + {e}[0]", "real" => $"{e} * 4", _ => $"{{{e}}}" };

        for (var left = Between(1, 3); left > 0; left--)
        {
            var type = Pick("string", "string", "real", "int", en, $"logic [{Pick(7, 12, 31, 39, 63, 69, 99)}:0]"); int[] sizes = [.. Times(P(0.25) ? 2 : 1, () => Between(2, 5))];
            var down = P(0.25); var x = New("T"); tables.Add((x, type, sizes, down));
            decl.Add($"localparam {type} {x}{string.Concat(sizes.Select(s => down ? $"[{s - 1}:0]" : P(0.5) ? $"[{s}]" : $"[0:{s - 1}]"))} = {List(type, sizes)};");
        }
        var cells = false;
        for (var left = Between(3, 7); left > 0; left--)
        {
            var (x, type, sizes, down) = r.One(tables); string i = New("k"), whole = sizes.Length == 1 ? x : $"{x}[{Index(sizes[0])}]"; var size = sizes[^1]; var at = $"{whole}[{Index(size)}]"; bool numbers = type is not ("string" or "real") && type != en;
            switch (Pick("read", "read", "copy", "part", "equal", "each", "text", "add", "best", "block", "module", "name", "inside"))
            {
                case "copy": head.Add($"{type} {i} [{(down ? $"{size - 1}:0" : $"{size}")}];"); body.AddRange([$"{i} = {whole};", Fold(Number(type, $"{i}[{Index(size)}]"))]); break;
                case "part" when size > 2:
                {
                    var from = Between(0, size - 2); head.Add($"{type} {i} [{(down ? "1:0" : "2")}];");
                    body.AddRange([$"{i} = {whole}[{(down ? $"{from + 1}:{from}" : $"{from}:{from + 1}")}];", Fold(Number(type, $"{i}[{Index(2)}]"))]); break;
                }
                case "equal": head.Add($"{type} {i} [{(down ? $"{size - 1}:0" : $"{size}")}];"); body.AddRange([$"{i} = {whole};", $"if ({Value(new Vec(1), 1, c)}) {i}[{Index(size)}] = {Element(type)};", Fold($"{{{i} == {whole}, {whole} != {i}}}")]); break;
                case "each": body.Add(sizes.Length == 1 ? $"foreach ({x}[{i}]) {Fold(Number(type, $"{x}[{i}]"))}" : $"foreach ({x}[{i}, {i}b]) {Fold(Number(type, $"{x}[{i}][{i}b]"))}"); break;
                // Verilator 5.050 writes descending arrays from the lowest index, and something else for a constant array of texts or reals.
                case "text" when !down || knownFaults: body.Add($"$display(\"RP TB {x} %0t %p\", $time, {(P(0.3) || !numbers && type != en && !knownFaults ? at : whole)});"); break;
                case "add" when numbers: body.Add(Fold($"{whole}.{Pick("sum()", "xor()", "and()", "or()", "sum() with (item ^ 5)")}")); break;
                // Verilator 5.050 searches a descending range from its lowest index, and takes negative numbers for the largest.
                case "best" when numbers: head.Add($"{type} {i}[$];"); body.AddRange([$"{i} = {whole}.{(!knownFaults && type == "int" && (down || P(0.4)) ? "unique()" : !knownFaults && type == "int" ? Pick($"find with (item > {Element(type)})", $"find_first with (item != {Element(type)})") : down && !knownFaults ? Pick("min()", "max()", "unique()") : Pick("min()", "max()", "unique()", $"find with (item > {Element(type)})", $"find_first with (item != {Element(type)})"))};", $"foreach ({i}[{i}j]) {Fold($"{i}[{i}j]")}"]); break;
                case "name" when type == en: body.Add($"$display(\"RP TB {x} %0t %s %0d\", $time, {at}.name(), {at});"); break;
                case "inside" when type is "int" or "string": body.Add(Fold($"{at} inside {{{Element(type)}, {(sizes.Length == 1 ? x : at)}}}")); break;
                case "block" when sizes.Length == 1 && type is "string" or "real" or "int":
                {
                    var g = New("g"); var o = new Sig(New("w"), INT); decl.Add($"int {o.Name}[{size}];");
                    items.Add([$"for (genvar {g} = 0; {g} < {size}; {g}++) begin : {g}_b", $"  if ({x}[{g}] {Pick("==", "!=")} {(P(0.5) ? $"{x}[{Between(0, size - 1)}]" : Element(type))}) assign {o.Name}[{g}] = {Value(INT, 1, c)};", $"  else assign {o.Name}[{g}] = {Between(0, 999)};", "end"]);
                    body.Add(Fold($"{o.Name}[{Index(size)}]")); break;
                }
                case "module" when sizes.Length == 1 && type is "string" or "real":
                {
                    cells = true; var u = New("u"); string words = type == "string" ? x : "", reals = type == "real" ? x : ""; if (P(0.3)) { words = type == "string" ? List("string", [size]) : words; reals = type == "real" ? List("real", [size]) : reals; if (down) break; }
                    decl.Add($"int {u}_o;"); List<string> given = [$".N({size})"]; if (words != "" && !down) given.Add($".S({words})"); if (reals != "" && !down) given.Add($".R({reals})");
                    if (given.Count > 1) given[0] = ".N(" + size + ")";
                    items.Add([$"{of} #({Join(given)}) {u}(.k({Index(size)}), .o({u}_o));"]); body.Add(Fold($"{u}_o")); break;
                }
                default: body.Add(Fold(Number(type, at))); break;
            }
        }
        // Compare three equivalent reads without relying on the other simulator's transcript.
        // Use a two-state selector so that ?: and if agree even in a four-state run.
        foreach (var (x, type, sizes, _) in tables)
        {
            if (sizes.Length != 1 || type is "real" or "string") continue;
            string pick = x + "_pick", expected = x + "_expected";
            head.Add($"bit {pick};");
            head.Add($"{type} {expected};");
            body.Add($"{pick} = {n}[0];");
            body.Add($"if ({pick}) {expected} = {x}[1]; else {expected} = {x}[0];");
            string choice = $"({pick} ? {x}[1] : {x}[0])";
            body.Add($"if ({x}[{pick}] !== {expected} || {choice} !== {expected} || " +
                $"$sformatf(\"%p\", {x}[{pick}]) != $sformatf(\"%p\", {expected}) || " +
                $"$sformatf(\"%p\", {choice}) != $sformatf(\"%p\", {expected})) $display(\"RULE table {x} %m %0t\", $time);");
            break;
        }
        var reg = new Sig(New("r"), INT, Edges.P); decl.Add($"int {reg.Name} = 0;"); List<string> outside = [$"typedef enum logic [2:0] {{{Join(labels.Select((l, k) => $"{l} = {k * 2}"))}}} {en};"];
        if (cells) outside.AddRange([$"module {of} #(parameter int N = 2, parameter string S[N] = '{{default: \"none\"}}, parameter real R[N] = '{{default: 0.5}}) (input int k, output int o);",
            "  int first;", "  if (R[0] > 1.0 || S[N - 1] == \"none\") initial first = 7; else initial first = S[0].len();", "  assign o = first + S[k].len() * 16 + int'(R[k] * 4) + (S[k] == S[0] ? 1000 : 0);", "endmodule"]);
        items.Add(["always @(posedge clk) begin", .. head.Select(h => "  automatic " + h), $"  automatic int {n} = 0;", .. body.In(), $"  {reg.Name} <= {n};", "end"]);
        modules.Insert(0, outside);
        return Known([reg], decl, items);
    }
}
