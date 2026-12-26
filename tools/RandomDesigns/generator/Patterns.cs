namespace RandomDesigns;

/// <summary>
/// Assignment patterns for records, packed rows and arrays in every place that takes one. Each value is stored a second time without a
/// pattern, one member after the other, and a design prints RULE where the two differ.
/// </summary>
public sealed partial class Gen
{
    /// <summary>A type with a name of its own. Parts: the members of a record. Of: what an array or packed rows hold, from Left to Right.</summary>
    sealed record Form(string Name, string Kind, int Width = 0, List<(string Name, Form Type)>? Parts = null, Form? Of = null, int Left = 0, int Right = 0)
    {
        public IEnumerable<int> Places() => Left <= Right ? Enumerable.Range(Left, Right - Left + 1) : Enumerable.Range(Right, Left - Right + 1).Reverse();
        /// <summary>The parts by the text that selects them, from left to right.</summary>
        public IEnumerable<(string At, Form Type)> Inside() => Parts?.Select(p => ($".{p.Name}", p.Type)) ?? (Of is null ? [] : Places().Select(i => ($"[{i}]", Of)));
        public IEnumerable<string> Leaves() => Kind == "bits" ? [""] : Inside().SelectMany(p => p.Type.Leaves().Select(l => p.At + l));
        public bool HasRows() => Kind == "rows" || Inside().Any(p => p.Type.HasRows());
    }

    List<Sig> Patterns(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); var none = new Ctx([]); List<string> types = []; string n = New("n"), tag = New("pt"); List<List<string>> outside = [];

        Form Named(string text, Form f) { var name = New("ty"); types.Add($"typedef {text.Replace("@", name)};"); return f with { Name = name }; }
        Form NewForm(int depth, bool packed)
        {
            var kind = depth == 0 ? "bits" : Pick("record", "record", "record", "rows", packed ? "rows" : "fixed", "bits");
            if (kind == "bits")
            {
                var w = Pick(1, 2, 3, 4, 5, 7, 8, 9, 12, 16, 17, 31, 32, 33, 40, 64, 65, 70);
                return w switch { 8 when P(0.4) => new("byte", kind, w), 32 when P(0.5) => new("int", kind, w), _ => new($"{Pick("logic", "logic", "bit")} {(P(0.25) ? "signed " : "")}[{w - 1}:0]", kind, w) };
            }
            if (kind == "record")
            {
                var tight = packed || P(0.7); var parts = Enumerable.Range(0, Between(1, 4)).Select(i => ($"f{i}", NewForm(depth - 1, tight))).ToList();
                return Named($"struct {(tight ? "packed " : "")}{{{string.Join(" ", parts.Select(p => $"{p.Item2.Name} {p.Item1};"))}}} @", new("", tight ? "packed" : "record", parts.Sum(p => p.Item2.Width), parts));
            }
            int count = Between(2, 4), low = P(0.2) ? 1 : 0; var down = kind == "rows" ? P(0.8) : P(0.3); var (left, right) = down ? (low + count - 1, low) : (low, low + count - 1);
            var of = NewForm(depth - 1, packed || kind == "rows");
            if (kind == "fixed") return Named($"{of.Name} @ [{left}:{right}]", new("", kind, 0, null, of, left, right));
            // A vector type takes no second packed dimension after its name.
            if (of.Kind == "bits") return Named($"logic [{left}:{right}][{of.Width - 1}:0] @", new("", kind, count * of.Width, null, new("", "bits", of.Width), left, right));
            return Named($"{of.Name} [{left}:{right}] @", new("", kind, count * of.Width, null, of, left, right));
        }

        // A pattern for the type, and the plain stores that give the same value.
        (string Text, List<(string At, string Value)> Plain) Pattern(Form f, Ctx d, bool top = true)
        {
            if (f.Kind == "bits") { var v = Value(new Vec(P(0.6) ? f.Width : Between(1, 40)), P(0.7) ? 1 : 2, d); return (v, [("", v)]); }
            if (!top && f.Kind is "packed" or "rows" && P(0.1)) { var v = $"{f.Width}'({Value(new Vec(f.Width), 1, d)})"; return (v, [("", v)]); }
            var inside = f.Inside().ToList(); List<(string, string)> plain = [];
            string One((string At, Form Type) p) { var (text, stores) = Pattern(p.Type, d, false); plain.AddRange(stores.Select(s => (p.At + s.At, s.Value))); return text; }
            // How a default reaches the parts of packed rows is read in two ways.
            var spread = !f.HasRows() && P(0.3);
            if (spread && P(0.3)) { var v = Pick("'0", "'1", "1'b1"); return ($"'{{default: {v}}}", [.. f.Leaves().Select(l => (l, v))]); }
            if (f.Of is not null && P(0.15))
            {
                var (text, stores) = Pattern(f.Of, d, false);
                return ($"'{{{inside.Count}{{{text}}}}}", [.. inside.SelectMany(p => stores.Select(s => (p.At + s.At, s.Value)))]);
            }
            if (P(0.5)) return ($"'{{{Join(inside.Select(One).ToList())}}}", plain);
            var keyed = r.Some(inside, spread ? Between(1, inside.Count) : inside.Count); var parts = keyed.Select(p => $"{p.At.Trim('.', '[', ']')}: {One(p)}").ToList();
            if (spread)
            {
                var v = Pick("'0", "'1", "1'b1"); parts.Insert(Between(0, parts.Count), $"default: {v}");
                foreach (var p in inside.Where(p => !keyed.Contains(p))) plain.AddRange(p.Type.Leaves().Select(l => (p.At + l, v)));
            }
            return ($"'{{{Join(parts)}}}", plain);
        }

        List<string> Fill(string name, List<(string At, string Value)> plain) => [.. plain.Select(p => $"{name}{p.At} = {p.Value};")];
        List<string> Check(Form f, string has, string wants) =>
            [$"if ({string.Join(" || ", f.Leaves().Select(l => $"{has}{l} !== {wants}{l}"))}) $display(\"RULE pattern {New("rl")} %m %0t\", $time);",
             .. f.Leaves().Take(6).Select(l => $"{n} = {{{n}[30:0], {n}[31]}} ^ 32'({has}{l});")];

        List<string> Loop(Form f, string of)
        {
            if (f.Of is null) return [];
            var i = New("i"); return [$"foreach ({of}[{i}]) {n} = {{{n}[30:0], {n}[31]}} ^ 32'({of}[{i}]{f.Of.Leaves().First()}) ^ {i};"];
        }

        List<string> Step()
        {
            List<string> head = [], body = []; var f = NewForm(Between(1, 3), P(0.5)); if (f.Kind == "bits") f = NewForm(1, true) is { Kind: not "bits" } g ? g : Named("struct packed {logic [4:0] f0; logic [11:0] f1;} @", new("", "packed", 17, [("f0", new("logic [4:0]", "bits", 5)), ("f1", new("logic [11:0]", "bits", 12))]));
            string e = New("e"), x = New("x"), t = f.Name; head.Add($"{t} {e};");
            var kind = Pick("start", "store", "either", "later", "element", "queue", "queue", "map", "argument", "argument", "result", "default", "output", "field", "object", "interface", "interface", "constant", "typed", knownFaults ? "cast" : "typed");
            string Say(Ctx d) { var (text, plain) = Pattern(f, d); body.AddRange(Fill(e, plain)); return text; }
            switch (kind)
            {
                case "start": { var (text, plain) = Pattern(f, c); head.Add($"{t} {x} = {text};"); body.AddRange(Fill(e, plain)); body.AddRange(Check(f, x, e)); break; }
                case "store": decl.Add($"{t} {x};"); body.Add($"{x} = {Say(c)};"); body.AddRange(Check(f, x, e)); break;
                case "either":
                {
                    var (one, first) = Pattern(f, c); var (two, second) = Pattern(f, c); var test = Bit(1, c); head.Add($"{t} {x};");
                    body.AddRange([$"if ({test}) begin", .. Fill(e, first).In(), "end else begin", .. Fill(e, second).In(), "end", $"{x} = {test} ? {one} : {two};", .. Check(f, x, e)]); break;
                }
                case "later":
                    decl.AddRange([$"{t} {x};", $"{t} {x}_;"]); body.AddRange([$"{x} <= {Say(c)};", $"{x}_ <= {e};"]);
                    items.Add([$"always @(negedge clk) if ({string.Join(" || ", f.Leaves().Select(l => $"{x}{l} !== {x}_{l}"))}) $display(\"RULE pattern {New("rl")} %m %0t\", $time);"]); break;
                case "element":
                {
                    int count = Between(2, 4); decl.Add($"{t} {x} [{count}];"); var at = $"{x}[{Between(0, count - 1)}]";
                    if (P(0.5)) body.Add($"{at} = {Say(c)};");
                    else { var pick = Between(0, count - 1); at = $"{x}[{pick}]"; body.Add($"{x} = '{{{Join(Enumerable.Range(0, count).Select(i => i == pick ? Say(c) : Pattern(f, c).Text).ToList())}}};"); }
                    body.AddRange(Check(f, at, e)); break;
                }
                case "queue":
                {
                    var open = P(0.3); head.Add($"{t} {x}[{(open ? "" : "$")}];"); var last = $"{x}[{x}.size() - 1]";
                    var way = open ? "whole" : Pick("whole", "push", knownFaults ? "join" : "push", "insert");
                    string other = Pattern(f, c).Text, text = Say(c);
                    if (P(0.25)) { body.AddRange([$"{x} = '{{{Pattern(f, c).Text}, {other}}};", $"{x}[1] = {text};", .. Check(f, $"{x}[1]", e)]); break; }
                    if (way != "whole") body.Add($"{x} = '{{{other}}};");
                    body.Add(way switch { "whole" => $"{x} = '{{{other}, {text}}};", "push" => $"{x}.push_back({text});", "insert" => $"{x}.insert(1, {text});", _ => $"{x} = {{{x}, {text}}};" });
                    body.AddRange(Check(f, last, e)); break;
                }
                case "map":
                    decl.Add($"{t} {x}[int];"); body.Add(f.Kind is not ("fixed" or "record") && P(0.6) ? $"{x} = '{{3: {Say(c)}, 8: {Pattern(f, c).Text}}};" : $"{x}[3] = {Say(c)};"); body.AddRange(Check(f, $"{x}[3]", e)); break;
                case "argument":
                {
                    var many = f.Kind != "fixed" && P(0.5); var open = many && P(0.4); var size = many ? open ? Pick("[$]", "[]") : "[2]" : ""; var fn = New("fp"); var keep = many ? "[1]" : "";
                    items.Add([$"function automatic {t} {fn}(input {t} a{size});", $"  return a{keep};", "endfunction"]); head.Add($"{t} {x};");
                    string text; if (many) { var other = Pattern(f, c).Text; text = $"'{{{other}, {Say(c)}}}"; } else text = Say(c);
                    body.Add($"{x} = {fn}({(P(0.3) ? $".a({text})" : text)});"); body.AddRange(Check(f, x, e)); break;
                }
                case "result":
                {
                    var fn = New("fp"); Vec v = new(Pick(5, 32, 40)); var inner = new Ctx([], locals: [("a", v)]); var (text, plain) = Pattern(f, inner);
                    items.Add([$"function automatic {t} {fn}(input {v.Decl()} a);", $"  return {text};", "endfunction"]); head.Add($"{v.Decl()} a;"); head.Add($"{t} {x};");
                    body.AddRange([$"a = {Value(v, 1, c)};", $"{x} = {fn}(a);", .. Fill(e, plain), .. Check(f, x, e)]);
                    return ["begin", .. head.Select(h => "  automatic " + h), .. body.In(), "end"];
                }
                case "default":
                {
                    var fn = New("fp"); var many = f.Kind != "fixed" && P(0.4); var other = Pattern(f, none).Text; var text = Say(none);
                    items.Add([$"function automatic {t} {fn}(input {t} a{(many ? "[2]" : "")} = {(many ? $"'{{{other}, {text}}}" : text)});", $"  return a{(many ? "[1]" : "")};", "endfunction"]);
                    head.Add($"{t} {x};"); body.Add($"{x} = {fn}();"); body.AddRange(Check(f, x, e)); break;
                }
                case "output":
                {
                    var tk = New("tp"); var many = f.Kind != "fixed" && P(0.5); var size = many ? Pick("[2]", "[$]", "[]") : ""; var other = Pattern(f, none).Text; var text = Say(none);
                    items.Add([$"task automatic {tk}(output {t} a{size});", $"  a = {(many ? $"'{{{other}, {text}}}" : text)};", "endtask"]);
                    head.Add($"{t} {x}{size};"); body.Add($"{tk}({x});"); body.AddRange(Check(f, x + (many ? "[1]" : ""), e)); break;
                }
                case "field":
                {
                    var cls = New("cp"); var size = f.Kind == "fixed" ? "" : Pick("", "[2]", "[$]"); var other = Pattern(f, none).Text; var text = Say(none);
                    decl.AddRange([$"class {cls};", $"  {t} f{size} = {(size == "" ? text : $"'{{{other}, {text}}}")};", "endclass", $"{cls} {x} = new;"]); body.AddRange(Check(f, $"{x}.f{(size == "" ? "" : "[1]")}", e)); break;
                }
                case "object":
                {
                    var cls = New("cp"); var deep = P(0.3); var size = f.Kind == "fixed" ? "" : Pick("", "[2]", "[$]"); decl.AddRange([$"class {cls};", $"  {t} f{size};", .. deep ? new[] { $"  {cls} n;" } : [], "endclass", $"{cls} {x} = new;"]);
                    if (deep) items.Add([$"initial {x}.n = new;"]); var at = $"{x}.{(deep ? "n." : "")}f"; if (deep) body.Add($"if ({x}.n != null) begin");
                    if (size == "") body.Add($"{at} = {Say(c)};"); else if (P(0.4)) body.AddRange([$"{at} = '{{{Pattern(f, c).Text}, {Pattern(f, c).Text}}};", $"{at}[1] = {Say(c)};"]); else { var other = Pattern(f, c).Text; body.Add($"{at} = '{{{other}, {Say(c)}}};"); }
                    body.AddRange(Check(f, at + (size == "" ? "" : "[1]"), e)); if (deep) body.Add("end"); break;
                }
                case "interface":
                {
                    var bi = New("bp"); var (cast, plain) = Pattern(f, none); var cls = New("cp");
                    outside.Add([$"class {cls};", $"  virtual {bi} v;", $"  function void put(); v.x = {cast}; endfunction", $"  function {t} id(); return v.id({cast}); endfunction", "endclass"]);
                    outside.Add([$"interface {bi};", $"  {t} x;", $"  {t} y [2];", $"  function automatic {t} id(input {t} a);", "    return a;", "  endfunction", "endinterface"]);
                    decl.AddRange([$"{bi} {x}();", $"virtual {bi} {x}v = {x};", $"{cls} {x}c = new;"]); items.Add([$"initial {x}c.v = {x};"]); head.Add($"{t} {x}r;");
                    var way = Pick("put", "id", "x", "y", "vx", "vy", "vid", "uid"); string at = way switch { "x" => $"{x}.x", "y" => $"{x}.y[1]", "vx" => $"{x}v.x", "vy" => $"{x}v.y[1]", _ => "" };
                    if (at != "") { body.Add($"{at} = {Say(c)};"); body.AddRange(Check(f, at, e)); break; }
                    if (way is "vid" or "uid") { body.Add($"{x}r = {x}{(way == "vid" ? "v" : "")}.id({Say(c)});"); body.AddRange(Check(f, $"{x}r", e)); break; }
                    body.AddRange(Fill(e, plain)); body.AddRange(way == "put" ? [$"{x}c.put();", .. Check(f, $"{x}.x", e)] : [$"{x}r = {x}c.id();", .. Check(f, $"{x}r", e)]); break;
                }
                case "constant": { var (text, plain) = Pattern(f, none); decl.Add($"{(P(0.5) ? "localparam" : "const")} {t} {x} = {text};"); body.AddRange([.. Fill(e, plain), .. Check(f, x, e), .. Loop(f, x)]); break; }
                case "typed": head.Add($"{t} {x};"); body.Add($"{x} = {t}{Say(c)};"); body.AddRange(Check(f, x, e)); break;
                case "cast": head.Add($"{t} {x};"); body.Add($"{x} = {t}'({Say(c)});"); body.AddRange(Check(f, x, e)); break;
            }
            return ["begin", .. head.Select(h => "  automatic " + h), .. body.In(), "end"];
        }

        var reg = new Sig(New("r"), INT, Edges.P); decl.Add($"int {reg.Name} = 0;"); List<string> code = [];
        for (var left = Between(2, 5); left > 0; left--) code.AddRange(Step());
        items.Add(["always @(posedge clk) begin", $"  automatic int {n} = 0;", .. code.In(), $"  {reg.Name} <= {n};", "end"]);
        modules.Insert(0, [.. types, .. outside.SelectMany(o => o)]);
        return [reg];
    }
}
