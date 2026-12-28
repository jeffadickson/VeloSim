namespace RandomDesigns;

/// <summary>Texts: values written in all formats, read back with $sscanf, and the methods and operators of strings.</summary>
public sealed partial class Gen
{
    List<Sig> Texts(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); string n = New("n"), tag = New("ft"), rec = New("ts"), en = New("te"); bool named = false;
        int Bits() => Pick(1, 2, 3, 4, 7, 8, 8, 9, 16, 16, 24, 31, 32, 32, 33, 40, 63, 64, 65, 72, 100, 128, 130);
        // Verilator 5.050 writes too many digits for a signed cast in %h, %b and %o, so the cast is made unsigned.
        string Data(int w, Ctx d) { var v = $"{w}'({Value(new Vec(w), 1, d)})"; return knownFaults ? v : $"{{{v}}}"; }
        // It also writes the bits above a signed value of a cast in %d, unless something makes the value wider.
        string Number(int w, Ctx d, bool signed = true) => !((signed || knownFaults) && P(0.3)) ? Data(w, d) : knownFaults ? $"$signed({Data(w, d)})" : $"{w + 1}'($signed({Data(w, d)}))";
        // Values that every C library writes the same: a small number of halves, eighths or a power of two.
        string RealOf(Ctx d) => Pick($"$itor($signed({Data(Pick(4, 12, 20), d)})) / {Pick("2.0", "8.0", "16.0")}", $"$itor({Data(10, d)}) * {Pick("0.25", "1024.0", "1.0")}", "0.0", "-1.5", "1.0e10", "2.5e-3");
        // Letters, digits and signs, never a character with a meaning of its own.
        string Word() => new([.. Times(Between(0, 9), () => r.One("abcdxyzABCDXYZ0123456789_-+.,:;/ ()"))]);
        string Literal() => $"\"{Word()}\"";
        string Filled() => $"\"{Word()}k\"";   // Verilator 5.050 prints a constant without any character as nothing with %0s, other values as a space
        string Text(Ctx d) => Pick(Literal(), Literal(), $"$sformatf(\"%0d\", {Number(Bits(), d)})", $"$sformatf(\"{Pick("%h", "%0h", "%0o", "x%0b")}\", {Data(Bits(), d)})", $"$sformatf(\"%s\", 24'h61_41_30 + {{{Data(2, d)}, 8'({Data(3, d)}), 8'({Data(3, d)})}})");

        // One conversion and its value.
        (string Format, string Value) Conversion(Ctx d)
        {
            switch (Pick("number", "number", "number", "number", "wide", "real", "real", "text", "text", "char", "vector", "time", "record", "name", "array", "none", "extra"))
            {
                case "number":
                    var f = Pick("d", "d", "h", "x", "b", "o", "D", "H", "X", "B", "O"); return ($"%{Pick("", "", "0", "0", "5", "12", "05", "-6", "020", "1")}{f}", Number(Bits(), d, f is "d" or "D"));
                case "wide": f = Pick("d", "h", "b", "o"); return ($"%{Pick("", "0", "40", "-45", "3")}{f}", Number(Pick(65, 96, 128, 130), d, f == "d"));
                case "real": return (Pick("%f", "%e", "%g", "%0.3f", "%.1f", "%8.2f", "%-10.3f", "%012.4f", "%.0f", "%.2e", "%14.3e", "%G", "%E", "%10g", "%.3g", "%0f", "%0g", "%0e", "%F"), RealOf(d));
                case "text": return (Pick("%s", "%s", "%0s", "%10s", "%-10s", "%1s", "%S"), Text(d));
                case "char": return ("%c", $"8'd{Between(48, 90)} + {Data(5, d)}");
                case "vector": return (Pick("%s", "%0s", "%-8s", "%8s"), $"{{{Join(Times(Between(1, 6), () => $"8'd{Between(48, 90)} + 8'({Data(5, d)})"))}}}");
                case "time": return (Pick("%0t", "%t", "%12t", "%-9t"), Pick("$time", $"{Data(12, d)}", "$realtime"));
                case "record": named = true; return (Pick("%p", "%0p"), $"{rec}'({{{Data(5, d)}, {Data(12, d)}, {en}'({Data(2, d)}), {Data(3, d)}}})");
                case "name": named = true; return (Pick("%s", "%10s", "%-9s"), $"{en}_f({en}'({Data(2, d)}))");
                case "array": var w = Bits(); return (Pick("%p", "%0p"), $"{tag}_a({Data(16, d)})");
                case "none": return (Pick("%%", "%m", "\\\"", "\\\\", "%%d", "\\101"), "");
                default: return (Pick("", "|", ", ", "0x"), "");
            }
        }
        (string Format, List<string> Values) Format(Ctx d, int most)
        {
            List<string> all = [], values = [];
            var minus = false;
            for (var left = Between(1, most); left > 0; left--)
            {
                var (f, v) = Conversion(d);
                // Verilator 5.050 keeps the minus sign of one field for all later fields with a width.
                if (minus && !knownFaults && !f.StartsWith("%-") && v != "") f = System.Text.RegularExpressions.Regex.Replace(f, @"^%\d*(\.\d+)?([a-zA-Z])$", m => m.Groups[2].Value is "c" or "p" ? m.Value : $"%0{m.Groups[1].Value}{m.Groups[2].Value}");
                minus |= f.StartsWith("%-"); all.Add(f); if (v != "") values.Add(v); if (P(0.5)) all.Add(Pick(" ", ":", "<", "=", "]", " a", "_"));
            }
            return (string.Concat(all), values);
        }
        static string Call(string format, List<string> values) => string.Join(", ", values.Prepend($"\"{format}\""));

        List<string> Step(Ctx d)
        {
            string s = New("m"), t = New("m"), i = New("k"); List<string> head = [$"string {s};"], body = [];
            string Fold(string e) => $"{n} = {{{n}[30:0], {n}[31]}} ^ int'({e});";
            var shown = false;
            switch (Pick("format", "format", "format", "list", "write", "scan", "scan", "parse", "digits", "cut", "compare", "join", "chars", "cast", "case", "queue", "map"))
            {
                case "format": { var (f, v) = Format(d, 5); body.Add(P(0.7) ? $"{s} = $sformatf({Call(f, v)});" : $"$sformat({s}, {Call(f, v)});"); break; }
                case "list":   // without a format, and with several
                {
                    List<string> parts = []; var radix = Pick("", "", "h", "b", "o");
                    for (var left = Between(1, 5); left > 0; left--)
                    {
                        if (P(0.3)) { var (f, v) = Format(d, 2); parts.Add(Call(knownFaults ? f : f.Replace("%-", "%"), v)); }   // the minus sign stays for the values without a format too
                        else parts.Add(Pick(Number(Bits(), d, radix == ""), Number(Bits(), d, radix == ""), $"\"{Word()}\"", RealOf(d), Text(d), "$time"));
                    }
                    if (P(0.6)) body.Add($"$swrite{radix}({s}, {Join(parts)});");
                    else { body.Add($"$display{radix}(\"RP TX {s} \", {Join(parts)});"); shown = true; }
                    break;
                }
                case "write": { var (f, v) = Format(d, 3); body.AddRange([$"$write(\"RP TX {s} %0t \", $time);", $"$write({Call(f, v)});", "$write(\"\\n\");"]); shown = true; break; }
                case "scan":
                {
                    List<string> format = [], values = [], ins = [], outs = [], after = [];
                    for (var left = Between(1, 4); left > 0; left--)
                    {
                        var v = New("m"); var w = Pick(4, 8, 16, 32, 33, 64, 80); var end = Pick(" ", ",", ":", " - ");
                        switch (Pick("d", "h", "b", "o", "s", "r", "skip", "c", "wide"))
                        {
                            case "d": if (!knownFaults) w = Math.Min(w, 64); head.Add($"logic signed [{w - 1}:0] {v} = {w}'d7;"); format.Add("%0d"); ins.Add("%d"); values.Add(P(0.5) ? Number(Math.Min(w, 62), d) : Number(8, d)); outs.Add(v); after.Add($"{v}|%0d"); break;
                            case "h": case "b": case "o": { var k = Pick("h", "x", "b", "o"); head.Add($"logic [{w - 1}:0] {v} = '0;"); format.Add($"%0{k}"); ins.Add($"%{k}"); values.Add(Data(w, d)); outs.Add(v); after.Add($"{v}|%h"); break; }
                            case "wide": head.Add($"logic [{w - 1}:0] {v} = '0;"); format.Add("%h"); ins.Add("%2h"); values.Add(Data(8, d)); outs.Add(v); after.Add($"{v}|%h"); break;
                            case "s": head.Add($"string {v} = \"old\";"); format.Add("%s"); ins.Add("%s"); values.Add($"$sformatf(\"w%0d\", {Data(8, d)})"); outs.Add(v); after.Add($"{v}|%s"); end = " "; break;
                            case "r": head.Add($"real {v} = 0.5;"); format.Add("%0.3f"); ins.Add(Pick("%f", "%g", "%e")); values.Add(RealOf(d)); outs.Add(v); after.Add($"{v}|%.3f"); break;
                            case "skip": format.Add("%0d"); ins.Add("%*d"); values.Add(Data(9, d)); break;
                            case "c": head.Add($"logic [7:0] {v} = 0;"); format.Add("%c"); ins.Add("%c"); values.Add($"8'd{Between(65, 85)} + {Data(2, d)}"); outs.Add(v); after.Add($"{v}|%h"); break;
                        }
                        format.Add(end); ins.Add(end);
                    }
                    // Sometimes the text ends early or doesn't fit, so later variables keep their values.
                    if (P(0.15)) ins.Insert(r.One(Enumerable.Range(0, ins.Count - (knownFaults ? 0 : 1)).ToList()), "#");
                    head.Add($"int {i};"); body.Add($"{s} = $sformatf({Call(string.Concat(format), values)});");
                    // Verilator 5.050 returns -1 when the text ends after some values were read, also in front of a sign that isn't there.
                    if (knownFaults && P(0.3)) body.Add($"if ({s}.len() > 4) {s} = {s}.substr(0, {Between(1, 4)});");
                    if (outs.Count == 0) { var v = New("m"); head.Add($"int {v} = 3;"); ins.Add("%d"); outs.Add(v); after.Add($"{v}|%0d"); }
                    body.Add($"{i} = $sscanf({s}, {Call(string.Concat(ins), outs)});");
                    body.Add($"{s} = {{{s}, $sformatf(\">%0d {string.Join(" ", after.Select(a => a.Split('|')[1]))}\", {i}, {Join(after.Select(a => a.Split('|')[0]))})}};");
                    break;
                }
                case "parse":
                {
                    var from = Pick($"$sformatf(\"%0d\", {Number(Bits(), d)})", $"$sformatf(\"%0h\", {Data(Bits(), d)})", "\"12_3x\"", "\"  9\"", "\"\"", "\"z1\"", "\"-15 7\"", "\"1e3\"", "\"2.75abc\"", "\"_5\"", "\"1010_12\"");
                    body.AddRange([$"{s} = {from};", $"{s} = $sformatf(\"%s %0d %h %0h\", {s}, {s}.atoi(), {s}.{Pick("atohex", "atooct", "atobin")}(), {s}.{Pick("atohex", "atooct", "atobin", "atoi")}());"]);
                    if (P(0.4) && (knownFaults || !from.Contains('_'))) body.Add($"{s} = $sformatf(\"%s %0.3f\", {s}, {s}.atoreal());"); // Verilator 5.050 stops at an underscore.
                    break;
                }
                case "digits": body.Add($"{s}.{Pick($"itoa({Number(Pick(8, 16), d)})", $"itoa(int'({Data(32, d)}))", $"hextoa({Data(Pick(9, 32), d)})", $"octtoa({Data(Pick(9, 32), d)})", $"bintoa({Data(Pick(9, 32), d)})", $"realtoa({RealOf(d)})")};"); break;
                case "cut": head.Add($"int {i} = int'({Data(4, d)}), {i}b = int'({Data(4, d)});"); body.AddRange([$"{s} = {Text(d)};", $"{s} = {{{s}.substr({i} - 2, {i}b), \"|\", {s}.{Pick("toupper()", "tolower()", "substr(0, 0)", "substr(1, 3)")}}};"]); break;
                case "compare":
                {
                    head.Add($"string {t};"); body.AddRange([$"{t} = {Text(d)};", $"{s} = {Pick(t, Text(d), $"{t}.toupper()", $"{{{t}, \"a\"}}")};"]);
                    string Sign(string e) => $"({e} > 0) - ({e} < 0)";
                    body.Add(Fold($"{{{s} == {t}, {s} != {t}, {s} < {t}, {s} <= {t}, {s} > {t}, {s} >= {t}}}")); body.Add(Fold(Pick($"32'({Sign($"{s}.compare({t})")})", $"32'({Sign($"{s}.icompare({t})")})", $"{s} inside {{\"a\", {t}, \"12\"}}")));
                    break;
                }
                case "join": body.Add($"{s} = {{{Join(Times(Between(1, 4), () => P(0.3) ? $"{{{Between(1, 3)}{{{Text(d)}}}}}" : Text(d)))}}};"); if (P(0.5)) body.Add($"{s} = {{{s}, \"-\", {s}}};"); if (P(0.3)) body.Add($"{s} = {{int'({Data(2, d)}){{{s}}}}};"); break;
                case "chars":
                    body.AddRange([$"{s} = {Text(d)};", Pick($"{s}.putc({Data(3, d)}, 8'd{Between(33, 90)});", $"if ({s}.len() > 2) {s}[{Between(0, 2)}] = 8'd{Between(65, 90)} + {Data(2, d)};", $"{s}.putc(1, \"q\");"), $"foreach ({s}[{i}]) {Fold($"{s}[{i}]")}", Fold($"{s}.getc({Data(3, d)})"), Fold($"{s}.len()")]); break;
                case "cast":
                {
                    var w = Pick(8, 16, 20, 24, 32, 64, 80); head.Add($"logic [{w - 1}:0] {t};"); body.Add($"{t} = {Pick(Filled(), Filled(), $"{{{Join(Times(3, () => $"8'd{Between(48, 90)} + 8'({Data(4, d)})"))}}}")};");
                    body.Add($"{s} = {Pick($"string'({t})", $"$sformatf(\"%s\", {t})", $"$sformatf(\"%0s\", {t})")};"); body.Add($"{s} = $sformatf(\"%s %h %0d\", {s}, {t}, {s}.len());"); break;
                }
                case "case": body.AddRange([$"{s} = $sformatf(\"%0d\", {Data(3, d)});", $"case ({s})", $"  \"1\", \"2\": {s} = {Literal()};", $"  \"3\": {s} = {{{s}, {s}}};", $"  default: {s} = {s} < \"5\" ? \"low\" : {{\"high\", {s}}};", "endcase"]); break;
                case "queue":
                    head.Add($"string {t}[$];"); body.AddRange([$"{t} = '{{{Join(Times(Between(1, 4), () => Text(d)))}}};", $"{t}.push_{Pick("back", "front")}({Text(d)});", Pick($"{t}.sort();", $"{t}.rsort();", $"{t}.reverse();", $"{t} = {t}.unique();", $"{t} = {t}.find with (item.len() > 2);", $"{t}.sort with (item.len());"), $"foreach ({t}[{i}]) {s} = {{{s}, \"/\", {t}[{i}]}};"]); break;
                case "map":
                    head.Add($"int {t}[string];"); body.AddRange([.. Times(Between(1, 4), () => $"{t}[{Text(d)}] = {Data(6, d)};"), $"foreach ({t}[{i}]) {s} = {{{s}, $sformatf(\"%s=%0d;\", {i}, {t}[{i}])}};", $"{s} = $sformatf(\"%s %p\", {s}, {t});"]); break;
            }
            if (!shown) body.Add(P(0.5) ? $"$display(\"RP TX {s} %0t [%s]\", $time, {s});" : $"foreach ({s}[{i}]) {Fold($"{s}[{i}]")}");
            return ["begin", .. head.Select(h => "  automatic " + h), .. body.In(), "end"];
        }

        var reg = new Sig(New("r"), INT, Edges.P); decl.Add($"int {reg.Name} = 0;"); List<string> code = [];
        if (P(0.4))   // in a function, which sees only its arguments
        {
            string f = New("fs"), x = New("x"); var w = Pick(8, 33, 64, 100); Ctx inner = new([], locals: [(x, new Vec(w))]);
            var body = Times(Between(1, 2), () => Step(inner)).SelectMany(s => s).ToList();
            items.Add([$"function automatic int {f}(input logic [{w - 1}:0] {x});", $"  int {n} = 0;", .. body.In(), $"  return {n};", "endfunction"]);
            code.Add($"{n} = {n} ^ {f}({Value(new Vec(w), 2, c)});");
        }
        for (var left = Between(2, 5); left > 0; left--) code.AddRange(Step(c));
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", $"  automatic int {n} = 0;", .. code.In(), $"  {reg.Name} <= {n};", "end"]);
        if (named)
            decl.AddRange([$"typedef enum logic [1:0] {{{en}_none, {en}_a, {en}_long_name, {en}_z}} {en};", $"typedef struct packed {{logic [4:0] a; logic signed [11:0] b; {en} e; bit [2:0] c;}} {rec};",
                $"function automatic string {en}_f(input {en} e);", "  return e.name();", "endfunction"]);
        decl.AddRange([$"typedef int {tag}_t [3];", $"function automatic {tag}_t {tag}_a(input logic [15:0] x);", $"  return '{{int'(x), int'(x[7:0]) - 9, 3}};", "endfunction"]);
        return Known([reg], decl, items);
    }
}
