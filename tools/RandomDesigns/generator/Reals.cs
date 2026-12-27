namespace RandomDesigns;

/// <summary>Real numbers in queues, arrays, maps, structures and objects, and the methods that order, add and search them.</summary>
public sealed partial class Gen
{
    List<Sig> Reals(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); string n = New("n"), rec = New("rr"), cls = New("rc"); bool record = false, member = false;
        string Whole(int w) => $"$signed({{{w}'({Value(new Vec(w), 1, c)})}})";
        // Small numbers of eighths, so that every order of adding them gives the same sum.
        string Number() => Pick($"$itor({Whole(8)}) / 8.0", $"$itor({Whole(5)}) * 0.5", $"{Between(-9, 9)}.5", "0.0", "1.25", "-3.0");
        string Item() => P(0.3) ? Pick(Whole(6), $"int'({Whole(4)})", $"{Between(0, 9)}") : Number();

        List<string> Step()
        {
            string x = New("x"), q = New("q"), i = New("k"); var type = Pick("real", "real", "shortreal"); var held = "";
            string Fold(string e) => $"{n} = {{{n}[30:0], {n}[31]}} ^ int'({e});";
            var kind = Pick("$", "$", "$", "[]", "3", "map", "row", "record", "object"); List<string> head = [$"{type} {x} = 0.0;"], body = [];
            string List(int least, int most) => $"'{{{Join(Times(Between(least, most), Item))}}}";
            string at = q; var count = Between(1, 4);
            switch (kind)
            {
                case "$": head.Add($"{type} {q}[$];"); body.Add($"{q} = {List(count, count)};"); break;
                case "[]": head.Add($"{type} {q}[];"); body.Add(P(0.5) ? $"{q} = {List(count, count)};" : $"{q} = new[{count}]({List(count, count)});"); break;
                // Verilator 5.050 visits a descending range from its lowest index.
                case "3": head.Add($"{type} {q} [{(knownFaults ? "2:0" : Pick("3", "-1:1"))}];"); body.Add($"{q} = {List(3, 3)};"); break;
                // Verilator 5.050 visits negative keys last.
                case "map": head.Add($"{type} {q}[int];"); body.AddRange(Times(count, () => $"{q}[{(knownFaults ? Whole(3) : $"{{3'({Value(new Vec(3), 1, c)})}}")}] = {Item()};")); break;
                case "row": head.Add($"{type} {q}[2][$];"); at = $"{q}[{Pick("0", "1", $"int'({{1'({Value(new Vec(1), 1, c)})}})")}]"; body.AddRange([$"{q}[0] = {List(1, 3)};", $"{q}[1] = {List(1, 3)};"]); break;
                case "record": record = true; type = "real"; head[0] = $"real {x} = 0.0;"; head.Add($"{rec} {q};"); at = $"{q}.items"; body.AddRange([$"{q}.name = \"r\";", $"{at} = {List(count, count)};"]); break;
                default: member = true; type = "shortreal"; head[0] = $"shortreal {x} = 0.0;"; head.Add($"{cls} {q};"); at = $"{q}.items"; body.AddRange([$"{q} = new;", $"{at} = {List(count, count)};"]); break;
            }
            bool grows = kind is "$" or "row" or "record" or "object", ordered = kind is not ("map" or "row" or "record");
            for (var left = Between(2, 5); left > 0; left--)
                switch (Pick("push", "push", "pop", "pop", "sort", "sum", "sum", "best", "find", "each", "text", "index"))
                {
                    case "push" when grows: body.Add($"{at}.push_{Pick("back", "front")}({Item()});"); break;
                    case "pop" when grows: body.AddRange([$"if ({at}.size() > 0) {x} = {Pick("", $"{x} + ")}{at}.pop_{Pick("back", "front")}();", Fold($"{x} * 8")]); break;
                    case "sort" when ordered: body.Add($"{at}.{Pick("sort()", "rsort()", "reverse()", "sort with (-item)", "rsort with (item * item + item / 8)")};"); break;
                    // Verilator 5.050 adds other containers, and shortreal, as whole numbers.
                    case "sum" when knownFaults || (kind is "$" or "3" && type == "real"): body.Add(Fold(Pick($"{at}.sum() * 8", $"{at}.product()", $"{at}.sum() with (item * 2)", $"{at}.sum() with (int'(item))"))); break;
                    case "best" when kind is "$" or "[]" or "3": held = New("b"); head.Add($"{type} {held}[$];"); body.AddRange([$"{held} = {at}.{Pick("min()", "max()", (knownFaults ? "min with (item * item + item / 8)" : "min with (item * item * 64 + item * 8)"), "unique()")};", $"foreach ({held}[{i}]) {Fold($"{held}[{i}] * 8")}"]); break;
                    case "find" when kind is "$" or "[]" or "3": held = New("b"); head.Add($"{type} {held}[$];"); body.AddRange([$"{held} = {at}.{Pick("find", "find_first", "find_last")} with (item {Pick("<", ">", "<=", ">=", "==", "!=")} {Pick("0.5", "1", "-2", x)});", Fold($"{held}.size()"), $"foreach ({held}[{i}]) {Fold($"{held}[{i}] * 8")}"]); break;
                    case "text" when kind != "3" && kind != "row": body.Add($"$display(\"RP RE {q} %0t %p\", $time, {at});"); break;
                    case "index" when kind is "$" or "[]" or "3": body.Add(Fold($"{at}[{Between(0, kind == "3" ? 1 : 0)}] * 4")); break;
                    default: if (kind != "row") body.Add($"foreach ({at}[{i}]) begin {x} = {x} * 0.5 + {at}[{i}]; {Fold($"{x} * 16")} end"); break;
                }
            if (kind == "row") body.Add($"foreach ({q}[{i}, {i}b]) {Fold($"{q}[{i}][{i}b] * 8")}");
            return ["begin", .. head.Select(h => "  automatic " + h), .. body.In(), "end"];
        }

        var reg = new Sig(New("r"), INT, Edges.P); decl.Add($"int {reg.Name} = 0;"); List<string> code = [];
        for (var left = Between(2, 5); left > 0; left--) code.AddRange(Step());
        if (P(0.4))
        {
            // Constants that others are made of. All are multiples of 1/16, so that no result is rounded.
            string pack = New("p"), number = New("tr"), first = New("C"), second = New("C"), third = New("C"), whole = New("C"), type = Pick("real", number, number);
            string Part() => Pick($"{Between(-9, 9)}.5", $"{Between(-20, 20)}", "0.25", "-1.75", "3");
            modules.Insert(0, [$"package {pack};", $"  typedef real {number};", $"  localparam {type} {first} = {Part()};", $"  localparam {type} {second} = {first} * {Between(2, 5)} + {Part()};", "endpackage"]);
            if (type != "real") type = $"{pack}::{number}";
            decl.AddRange([$"localparam {type} {third} = {pack}::{Pick(first, second)} * 0.5 {Pick("+", "-")} {Part()};", $"localparam int {whole} = {Pick("int'", "$rtoi")}({third} * 4);"]);
            code.AddRange([$"{n} ^= int'({pack}::{second} * 16 + {third} * 64) ^ {whole};", $"if ({third} > {pack}::{first}) {n}++;"]);
        }
        items.Add(["always @(posedge clk) begin", $"  automatic int {n} = 0;", .. code.In(), $"  {reg.Name} <= {n};", "end"]);
        if (record) decl.Add($"typedef struct {{string name; real items[$];}} {rec};");
        if (member) decl.AddRange([$"class {cls};", "  shortreal items[$];", "endclass"]);
        return Known([reg], decl, items);
    }
}
