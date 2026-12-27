namespace RandomDesigns;

/// <summary>Streaming operators: bits of vectors, arrays, queues, structures and texts in a new order, packed into something or taken apart.</summary>
public sealed partial class Gen
{
    /// <summary>
    /// A variable that a stream reads or fills. Bits: how many it has; Step: bits of an element whose number the stream decides, 0 for a fixed size.
    /// Flat: all its bits without a stream, "" if only the running model knows how many there are.
    /// </summary>
    sealed record Flow(string Decl, string Name, int Bits, int Step, List<string> Fill, List<string> Walk, string Kind, string Flat = "");

    List<Sig> Streams(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); List<Sig> made = []; SortedSet<int> folds = [], turns = []; string n = New("n"), tag = New("sf");
        int Bits() => Pick(1, 2, 3, 4, 5, 7, 8, 8, 8, 12, 16, 16, 24, 32, 32, 33, 40, 64, 65, 70);
        string Number(string e, int w) { folds.Add(w); return $"{n} = {tag}_{w}({e}, {n});"; }

        // Stream operator, its operands and the same bits without the operator. The size of a slice: a number, a type or nothing. `>>` doesn't use it.
        (string Text, string Flat, bool Turned) Order(string inside, string flat = "", int bits = -1)
        {
            var size = Pick("", "", "2", "3", "4", "4", "7", "8", "8", "13", "16", "32", "33", "byte ", "shortint ", "int ", "(1 + 2) ");
            if (size == "(1 + 2) ") size = "3 ";
            if (P(0.35)) return ($"{{>>{(P(0.8) || size == "" ? "" : " " + size)}{{{inside}}}}}", flat, false);
            if (bits > 0) { turns.Add(bits); flat = $"{tag}r_{bits}({flat}, {size switch { "" => "1", "byte " => "8", "shortint " => "16", "int " => "32", _ => size.Trim() }})"; }
            return ($"{{<<{(size == "" ? "" : " " + size)}{{{inside}}}}}", flat, true);
        }

        // A new variable. Room: the bits it has to have, or 0 for any. Dynamic: whether its size may depend on what it gets.
        Flow NewFlow(Ctx d, int room, bool dynamic, bool filled)
        {
            string name = New("m"), k = New("k"), word = Pick("logic", "bit");
            string Data(int w) => $"{w}'({Value(new Vec(w), 1, d)})";
            string One(int w) => w == 1 ? word : $"{word} {(P(0.2) ? "signed " : "")}[{w - 1}:0]";
            // Four-state models take only packed values in a stream.
            var kind = four ? "one" : Pick("one", "one", "fixed", "fixed", "table", knownFaults || P(0.15) ? "line" : "table", "record", dynamic ? "$" : "one", dynamic ? "[]" : "fixed", dynamic && room == 0 && filled && (knownFaults || P(0.2)) ? "string" : "fixed");
            static string All(IEnumerable<string> parts) => $"{{{string.Join(", ", parts)}}}";
            int Cut(int w) { var of = Enumerable.Range(1, w).Where(x => w % x == 0 && w / x <= 12).ToList(); return r.One(of); }
            if (kind == "string")
            {
                var text = Pick("\"a\"", "\"Stream\"", $"$sformatf(\"%0d\", {Data(8)})", $"$sformatf(\"%h\", {Data(20)})");
                return new($"string {name};", name, 0, 8, [$"{name} = {text};"], [$"foreach ({name}[{k}]) {Number($"{name}[{k}]", 8)}"], kind);
            }
            if (kind is "$" or "[]")
            {
                int w = room > 0 ? Cut(room) : Bits(), count = room > 0 ? room / w : Between(1, 6);
                // Verilator 5.050 puts the bits of a stream in the wrong places of wider elements.
                if (w > 64 && !filled && !knownFaults) (w, count) = (1, w * count);
                List<string> fill = kind == "$" ? [$"{name} = {{}};", .. Times(count, () => $"{name}.push_back({name}_t'({Data(w)}));")] : [$"{name} = new[{count}];", $"foreach ({name}[{k}]) {name}[{k}] = {Data(w)};"];
                if (kind == "$") decl.Add($"typedef {One(w)} {name}_t;");
                return new(kind == "$" ? $"{name}_t {name}[$];" : $"{One(w)} {name}[];", name, room > 0 ? room : count * w, w, fill, [$"foreach ({name}[{k}]) {Number($"{name}[{k}]", w)}", Number($"{name}.size()", 32)], kind, All(Enumerable.Range(0, count).Select(i => $"{name}[{i}]")));
            }
            if (kind == "record")
            {
                var parts = new List<int>(); var left = room > 0 ? room : Between(3, 90);
                // Verilator 5.050 can't stream a structure of one field.
                while (left > 0 && parts.Count < 4) { var w = parts.Count == 3 ? left : Math.Min(parts.Count == 0 && left > 1 ? left - 1 : left, Bits()); parts.Add(w); left -= w; }
                var all = parts.Sum(); var type = New("sr"); decl.Add($"typedef struct {{{string.Join(" ", parts.Select((w, i) => $"{One(w)} f{i};"))}}} {type};");
                return new($"{type} {name};", name, all, 0, [.. parts.Select((w, i) => $"{name}.f{i} = {Data(w)};")], [.. parts.Select((w, i) => Number($"{name}.f{i}", w))], kind, All(parts.Select((_, i) => $"{name}.f{i}")));
            }
            // Verilator 5.050 often fails at a row: C++ that doesn't compile, or the wrong bits.
            if (kind == "line")   // one row of an array, whose other rows have to stay as they are
            {
                int w = room > 0 ? Cut(room) : Bits(), count = room > 0 ? room / w : Between(2, 6), rows = Between(2, 3), at = r.Below(rows); string row = $"{name}[{at}]", l = New("k"), z = New("m"); string Walk(string of) => $"foreach ({of}[{k}, {l}]) {Number($"{of}[{k}][{l}]", w)}";
                List<string> order = P(0.3) ? ["begin", $"  automatic {One(w)} {z}[{rows}][{count}] = {name};", $"  {z}[{at}].{Pick("sort", "rsort", "reverse")}();", "  " + Walk(z), "end"] : [];
                return new($"{One(w)} {name}[{rows}][{count}] = '{{default: '0}};", row, count * w, 0, [$"foreach ({name}[{k}, {l}]) {name}[{k}][{l}] = {Data(w)} ^ {w}'({k} * 3 + {l});"],
                    [Walk(name), .. order], "line", All(Enumerable.Range(0, count).Select(i => $"{row}[{i}]")));
            }
            if (kind is "fixed" or "table")
            {
                int w = room > 0 ? Cut(room) : Bits(), count = room > 0 ? room / w : Between(2, 6), low = P(0.25) ? 1 : 0;
                if (kind == "table" && count % 2 == 0) return new($"{One(w)} {name}[2][{count / 2}];", name, count * w, 0, [$"foreach ({name}[i, j]) {name}[i][j] = {Data(w)} ^ {w}'(i * 3 + j);"], [$"foreach ({name}[i, j]) {Number($"{name}[i][j]", w)}"], "table", All(Enumerable.Range(0, count).Select(i => $"{name}[{i / (count / 2)}][{i % (count / 2)}]")));
                var down = (low != 0 || P(0.4)) && P(0.5); var range = down ? $"[{low + count - 1}:{low}]" : low == 0 && P(0.6) ? $"[{count}]" : $"[{low}:{low + count - 1}]";
                return new($"{One(w)} {name}{range};", name, count * w, 0, [$"foreach ({name}[{k}]) {name}[{k}] = {Data(w)} ^ {w}'({k});"], [$"foreach ({name}[{k}]) {Number($"{name}[{k}]", w)}"], "fixed", All(Enumerable.Range(low, count).Select(i => $"{name}[{(down ? 2 * low + count - 1 - i : i)}]")));
            }
            var bits = room > 0 ? room : Bits();
            return new($"{One(bits)} {name};", name, bits, 0, [$"{name} = {Data(bits)};"], [Number(name, bits)], "one", name);
        }

        // What stands between the braces of a stream that is read, the same without streams, and how many bits it has, or -1 if only the running model knows.
        (string Text, string Flat, int Bits) Source(Ctx d, List<string> head, List<string> body, bool dynamic, int depth)
        {
            List<string> parts = [], flat = []; var bits = 0; var open = false;
            for (var left = Between(1, 3); left > 0; left--)
            {
                if (depth > 0 && P(0.2)) { var (t, x, b) = Source(d, head, body, dynamic, depth - 1); var (e, y, _) = Order(t, x, b); parts.Add(e); flat.Add(y); if (b < 0) open = true; else bits += b; continue; }
                if (P(0.3)) { var w = Bits(); parts.Add(P(0.5) ? $"{w}'({Value(new Vec(w), 2, d)})" : $"{{{w}'({Value(new Vec(w), 1, d)})}}"); flat.Add(parts[^1]); bits += w; continue; }
                var f = NewFlow(d, 0, dynamic, true); head.Add(f.Decl); body.AddRange(f.Fill);
                if (f.Kind == "string") open = true; else bits += f.Bits;
                parts.Add(f.Name); flat.Add(f.Flat);
            }
            return (Join(parts), $"{{{Join(flat)}}}", open ? -1 : bits);
        }

        List<string> Step(Ctx d, bool dynamic)
        {
            List<string> head = [], body = []; void Rule(string has, string wants, int pad) => body.Add($"if ({has} !== {(pad > 0 ? $"{{{wants}, {pad}'b0}}" : wants)}) $display(\"RULE stream {New("rl")} %m %0t\", $time);");
            var (text, flat, bits) = Source(d, head, body, dynamic, 1); var (stream, turned, _) = Order(text, flat, bits);
            // Verilator 5.050 has no type for a stream in an expression, so each goes into a variable or a cast.
            if (bits < 0 || P(0.5))
            {
                // Packed: the target may be wider, then the rest is 0 on the right.
                if (bits < 0)
                {
                    var q = New("m"); var kind = Pick("[$]", "[]"); var w = Pick(8, 8, 4, 1, 2); head.Add($"{(w == 1 ? "bit" : $"bit [{w - 1}:0]")} {q}{kind};");
                    body.AddRange([$"{q} = {stream};", $"foreach ({q}[k]) {Number($"{q}[k]", w)}", Number($"{q}.size()", 32)]);
                }
                else
                {
                    var t = NewFlow(d, P(0.6) ? bits : bits + Between(1, 40), dynamic, false); head.Add(t.Decl); body.Add($"{t.Name} = {stream};"); body.AddRange(t.Walk);
                    Rule(t.Step == 0 ? t.Flat : $"{{{Join(Enumerable.Range(0, (bits + t.Step - 1) / t.Step).Select(i => $"{t.Name}[{i}]"))}}}", turned, t.Step == 0 ? t.Bits - bits : (t.Step - bits % t.Step) % t.Step);
                }
            }
            else
            {
                // Taken apart: the targets take all bits or leave some on the right. Only a variable may have more bits than they take, not another stream.
                var take = P(0.7) ? bits : Math.Max(1, bits - Between(1, 9)); List<Flow> to = []; var left = take; var one = dynamic;
                while (left > 0 && to.Count < 4)
                {
                    var w = to.Count == 3 || P(0.3) ? left : Between(1, left); var f = NewFlow(d, w, one && take == bits, false); if (f.Step > 0) one = false;
                    to.Add(f); left -= w;
                }
                foreach (var f in to) { head.Add(f.Decl); if (f.Step > 0 && P(0.5)) body.AddRange(f.Fill); }
                string value;
                if (P(0.5) && take == bits) value = stream;
                else { var v = New("m"); head.Add($"logic [{bits - 1}:0] {v};"); body.Add($"{v} = {stream};"); value = v; }
                var (target, wanted, other) = Order(Join(to.Select(f => f.Name)), turned, bits);
                // Which bits a `<<` leaves out is read in two ways, see README.md.
                if (take != bits && other && !knownFaults) (target, wanted, other) = ($"{{>>{{{Join(to.Select(f => f.Name))}}}}}", turned, false);
                body.Add($"{target} = {value};"); foreach (var f in to) body.AddRange(f.Walk);
                if (take == bits || !other) Rule($"{{{Join(to.Select(f => f.Flat))}}}", take == bits ? wanted : $"{bits}'({wanted}) >> {bits - take}", 0);
            }
            return ["begin", .. head.Select(h => "  automatic " + h), .. body.In(), "end"];
        }

        var reg = new Sig(New("r"), INT, Edges.P); made.Add(reg); decl.Add($"int {reg.Name} = 0;"); List<string> code = [];
        if (P(0.4))   // in a function, which sees only its arguments
        {
            string f = New("fs"), x = New("x"); var w = Pick(8, 33, 64, 100); Ctx inner = new([], locals: [(x, new Vec(w))]);
            var body = Times(Between(1, 2), () => Step(inner, !four)).SelectMany(s => s).ToList();
            items.Add([$"function automatic int {f}(input logic [{w - 1}:0] {x});", $"  int {n} = 0;", .. body.In(), $"  return {n};", "endfunction"]);
            code.Add($"{n} = {n} ^ {f}({Value(new Vec(w), 2, c)});");
        }
        for (var left = Between(1, 3); left > 0; left--) code.AddRange(Step(c, !four));
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", $"  automatic int {n} = 0;", .. code.In(), $"  {reg.Name} <= {n};", "end"]);
        if (P(0.5))   // without a process
        {
            int a = Bits(), b = Bits(), e = Pick(1, 2, 4, 8); string s = New("w"), t = New("w"), u = New("w"); var cc = new Ctx(sigs);
            foreach (var (name, w) in new[] { (s, a), (t, b) }) { var sig = new Sig(name, new Vec(w)) { Src = cc.Sources() }; made.Add(sig); decl.Add($"{sig.Decl()};"); }
            var whole = $"{{{a}'({Value(new Vec(a), 1, cc)}), {b}'({Value(new Vec(b), 2, cc)})}}"; var src = cc.Sources();
            foreach (var m in made.Skip(1)) m.Src = src;
            var way = Pick("assign", "always_comb"); items.Add([$"{way} {Order($"{s}, {t}").Text} = {(P(0.4) ? Order(whole).Text : whole)};"]);
            if (P(0.6)) { var y = new Sig(New("w"), new Vec(a + b)) { Src = src }; decl.Add($"{y.Decl()};"); made.Add(y); items.Add([$"assign {y.Name} = {Order($"{t}, {s}").Text};"]); }
        }
        if (!four && P(0.5))   // stored at the end of the time step, so what follows still sees the old elements
        {
            int w = Bits(), count = Between(2, 4); string all = New("m"), one = P(knownFaults ? 0.5 : 0.9) ? "" : $"[{r.Below(2)}]"; var y = new Sig(New("r"), new Vec(w * count), Edges.P); made.Add(y);
            decl.AddRange([$"logic [{w - 1}:0] {all}{(one == "" ? "" : "[2]")}[{count}] = '{{default: '0}};", $"{y.Decl()} = '0;"]); var v = $"{w * count}'({Value(new Vec(w * count), 2, c)})";
            items.Add(["always @(posedge clk) begin", $"  {Order(all + one).Text} <= {(P(0.5) ? v : Order($"{{{v}}}").Text)};", $"  {y.Name} <= {{{Join(Enumerable.Range(0, count).Select(i => $"{all}{one}[{i}]"))}}};", "end"]);
        }
        foreach (var w in folds)
            items.Insert(0, [$"function automatic int {tag}_{w}(input logic [{w - 1}:0] x, input int n);", $"  for (int i = 0; i < {w}; i++) n = {{n[30:0], n[31]}} ^ {{31'd0, x[i]}};", "  return n;", "endfunction"]);
        foreach (var w in turns)
            items.Insert(0, [$"function automatic logic [{w - 1}:0] {tag}r_{w}(input logic [{w - 1}:0] x, input int size);", $"  for (int i = 0; i < {w}; i++) {tag}r_{w}[{w - 1} - (i / size) * size - ((i / size + 1) * size > {w} ? {w} - (i / size) * size : size) + 1 + i % size] = x[i];", "endfunction"]);
        return Known(made, decl, items);
    }
}
