namespace RandomDesigns;

/// <summary>Local arrays, queues, maps and texts, which start afresh whenever their block or subroutine is entered, or keep their contents if they are static.</summary>
public sealed partial class Gen
{
    /// <summary>What a local array is made of. Whole: it has no value of its own at the start, so all of it is set first.</summary>
    sealed record Item(string Type, Func<Ctx, string> Value, Func<string, string> Number, bool Whole, Func<string> Constant, bool Defaults = true);

    /// <summary>A local variable: its dimensions, how many elements it has and the lowest index. Kind: fixed, $, map, [] or one for no array.</summary>
    sealed record Local(string Name, Item Of, string Kind, int N, int Low, string Bounds) { public string Decl => $"{Of.Type} {Name}{Bounds}"; }

    Item NewItem()
    {
        // Verilator 5.050 prints 1'(a) with all bits of a, if a is signed.
        if (P(0.15)) return new Item("string", c => Pick("\"\"", "\"ab\"", $"$sformatf(\"%0d\", 6'd63 & ({Value(new Vec(6), 1, c)}))"), e => $"{e}.len()", false, () => Pick("\"\"", "\"xyz\""));
        if (P(0.3)) { var p = PackedType(); return new Item(p.Decl(), c => Value(p, 2, c), e => $"$countones({e})", true, () => Init(p), !Zeroed(p) && !p.HoldsEnum()); }
        Vec t = P(0.3) ? INT : BITS(Width()); return new Item(t.Decl(), c => Value(t, 2, c), e => $"$countones({e})", false, () => Init(t));
    }

    Local NewLocal(Item of)
    {
        var kind = four || P(0.6) ? "fixed" : Pick("$", "map", "[]", "one"); int n = Between(1, 6), low = P(0.3) ? Between(1, 3) : 0;
        if (kind != "fixed") low = 0;
        if (kind == "[]" && of.Whole) kind = "$";   // new[] adds elements without a value
        var bounds = kind switch { "fixed" => low == 0 && P(0.6) ? $"[{n}]" : P(0.5) ? $"[{low}:{low + n - 1}]" : $"[{low + n - 1}:{low}]", "$" => "[$]", "map" => "[int]", "[]" => "[]", _ => "" };
        return new Local(New("l"), of, kind, n, low, bounds);
    }

    /// <summary>
    /// Clocked code with local variables, at the top, in a loop, in functions that change their own copy of an argument, call themselves
    /// or return an array, and in tasks. What an earlier run left behind shows in the numbers that go into a register.
    /// </summary>
    List<Sig> Scratch(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); string n = New("n"), i = New("i"); Vec small = new(5); List<Sig> made = [];
        Sig Reg(Ty x) { var s = new Sig(New("r"), x, Edges.P); made.Add(s); decl.Add($"{s.Decl()} = {Init(x)};"); return s; }
        // Verilator 5.050 loses bits in a narrow cast of a shift, so there is none here.
        string Place(Ctx d) => $"(({Value(small, 1, d)}) & 5'd31)";
        string At(Local a, string e) => a.Kind == "map" ? $"[{e} % 4]" : $"[{(a.Low > 0 ? $"{a.Low} + " : "")}{e} % {a.N}]";
        string Mix(string e) => $"{n} = ({n} << 1) ^ {n}[31] ^ ({e});";
        string Walk(Local a) => a.Kind == "one" ? Mix(a.Of.Number(a.Name)) : $"foreach ({a.Name}[k]) {Mix($"{a.Of.Number($"{a.Name}[k]")} + k")}";
        // Verilator 5.050 calculates the elements of a pattern as if they had the sign of the array's elements, unless they are concatenations.
        // For a queue or a dynamic array it also keeps too many bits of them.
        string Part(Local a, Ctx d) => knownFaults ? a.Of.Value(d) : a.Kind != "fixed" || a.Of.Whole ? a.Of.Constant() : a.Of.Type == "string" ? a.Of.Value(d) : $"{{{Expr(2, d).E}}}";
        string All(Local a, Ctx d) => a.Kind == "one" ? a.Of.Value(d) : P(0.4) && a.Kind == "fixed" && a.Of.Defaults ? $"'{{default: {Part(a, d)}}}"
            : a.Kind == "map" ? $"'{{{Join(Enumerable.Range(0, Between(1, 3)).Select(k => $"{k}: {Part(a, d)}"))}}}" : $"'{{{Join(Times(a.Kind == "fixed" ? a.N : Between(1, 3), () => Part(a, d)))}}}";
        // A store that doesn't always happen, so that the old contents would show.
        List<string> Store(Local a, Ctx d)
        {
            string when = P(0.7) ? $"if ({Bit(2, d)}) " : "", v = New("v");
            return a.Kind switch
            {
                "one" => [when + $"{a.Name} = {a.Of.Value(d)};"],
                // Verilator 5.050 calculates an argument of push_back with too few bits.
                "$" => [when + "begin", $"  automatic {a.Of.Type} {v} = {a.Of.Value(d)};", $"  {a.Name}.push_{Pick("back", "front")}({v});", "end"],
                "[]" => ["begin", $"  {when}{a.Name} = new[{Between(1, 4)}]({a.Name});", $"  if ({a.Name}.size() > 0) {a.Name}[{i} % {a.Name}.size()] = {a.Of.Value(d)};", "end"],
                _ => [when + $"{a.Name}{At(a, P(0.5) ? i : Place(d))} = {a.Of.Value(d)};"],
            };
        }
        // Declarations and statements of a block. Life: what may stand in front of a declaration there. Fresh: without a word it is automatic.
        (List<string> Head, List<string> Body, List<Local> Own) Block(Ctx d, string[] life, bool fresh, int depth, List<Func<Ctx, List<string>>> calls)
        {
            List<string> head = [], body = []; List<Local> own = [];
            for (var left = Between(1, 2); left > 0; left--)
            {
                var a = NewLocal(NewItem()); var how = r.One(life); var start = (how == "" ? fresh : how == "automatic ") && P(0.25) && (a.Kind != "map" || knownFaults);
                head.Add($"{how}{a.Decl}{(start ? $" = {All(a, d)}" : "")};"); own.Add(a);
                if (a.Of.Whole && !start && (a.Kind is "fixed" or "one")) body.Add($"{a.Name} = {All(a, d)};");
                if (P(0.5)) body.Add(Walk(a));
            }
            for (var left = Between(2, 4); left > 0; left--)
            {
                var a = r.One(own); var kind = Pick("store", "store", "store", "walk", "call", "call", "loop", "copy");
                if (kind == "loop" && depth > 0)
                {
                    var v = New("k"); var (h, b, _) = Block(d.With(loops: [.. d.Loops, (v, 3)]), life, fresh, depth - 1, calls);
                    body.AddRange([$"for (int {v} = 0; {v} < 3; {v}++) begin", .. h.In(), .. b.In(), "end"]);
                }
                else if (kind == "call" && calls.Count > 0) body.AddRange(r.One(calls)(d));
                else if (kind == "walk") body.Add(Walk(a));
                else if (kind == "copy" && a.Kind != "one")
                {
                    var u = a with { Name = New("u") }; body.AddRange(["begin", $"  automatic {u.Decl} = {a.Name};", .. Store(a, d).In(), "  " + Walk(u), "end"]);
                }
                else body.AddRange(Store(a, d));
            }
            body.AddRange(own.Where(a => a.Kind != "fixed" || P(0.8)).Select(Walk));
            // Static ones would grow for ever.
            body.AddRange(own.Where(a => a.Kind == "$").Select(a => $"if ({a.Name}.size() > 5) {a.Name}.delete();"));
            return (head, body, own);
        }
        List<Func<Ctx, List<string>>> known = [], functions = [];   // tasks can't be called in functions
        for (var left = Between(1, 3); left > 0; left--)
        {
            string f = New("lf"), y = New("y"), x = New("x"); var of = NewItem(); var a = NewLocal(of) with { Name = y }; Ctx inner = new([], locals: [(x, INT)]);
            var fixedOne = a.Kind == "fixed"; var kind = Pick("copy", "result", "again", "out", "keep"); if (kind == "result" && !fixedOne) kind = "copy";
            string word = New("lt"); decl.Add($"typedef {of.Type} {word}{a.Bounds};"); var arg = $"{word} {y}";
            var calls = kind == "out" ? known.ToList() : kind == "keep" ? [] : functions.ToList();
            var (h, b, mine) = Block(inner, kind == "keep" || P(0.7) ? [""] : ["", "automatic "], kind != "keep", 1, calls);
            List<string> top = [$"int {n} = {x};", $"int {i} = {x} & 7;"]; if (kind == "keep") top = [$"int {n};", $"int {i};"];
            List<string> Caller(Ctx d, Func<string, string> use, bool set)
            {
                var v = New("v"); var l = a with { Name = v };
                List<string> ls = ["begin", $"  automatic {word} {v};"]; if ((of.Whole || set) && (a.Kind != "map" || knownFaults)) ls.Add($"  {v} = {All(l, d)};");
                ls.Add("  " + use(v)); ls.Add("  " + Walk(l)); ls.Add("end"); return ls;
            }
            void Add(Func<Ctx, List<string>> call) { known.Add(call); if (kind != "out") functions.Add(call); }
            switch (kind)
            {
                case "copy":
                    decl.AddRange([$"function automatic int {f}(input int {x}, input {arg});", .. top.In(), .. h.In(), .. b.In(), .. Store(a, inner).In(), "  " + Walk(a), $"  return {n};", "endfunction"]);
                    Add(d => Caller(d, v => Mix($"{f}({Place(d)}, {v})"), P(0.7))); break;
                case "result":
                    decl.AddRange([$"function automatic {word} {f}(input int {x});", $"  {arg};", .. top.In(), .. h.In(), .. Times(of.Whole ? 1 : 0, () => $"  {y} = {All(a, inner)};"), .. b.In(), .. Store(a, inner).In(), $"  {y}{At(a, "1")} = {(of.Type == "string" || of.Whole ? of.Value(inner) : n)};", $"  return {y};", "endfunction"]);
                    Add(d => Caller(d, v => $"{v} = {f}({Place(d)});", P(0.3))); break;
                case "again":
                    decl.AddRange([$"function automatic int {f}(input int {x}, input {arg});", .. top.In(), .. h.In(), .. b.In(), .. Store(a, inner).In(), $"  if ({x} % 4 != 0) {Mix($"{f}({x} % 4 - 1, {y})")}", "  " + Walk(a), .. mine.Select(Walk).In(), $"  return {n};", "endfunction"]);
                    Add(d => Caller(d, v => Mix($"{f}({Place(d)}, {v})"), P(0.7))); break;
                case "out":
                    var way = of.Whole ? Pick("inout", "ref") : Pick("output", "inout", "ref"); if (four && way == "ref") way = "inout";
                    decl.AddRange([$"task automatic {f}(input int {x}, {way} {arg}, inout int {n});", $"  int {i} = {x} & 7;", .. h.In(), .. b.In(), .. Store(a, inner).In(), "endtask"]);
                    Add(d => Caller(d, v => $"{f}({Place(d)}, {v}, {n});", P(0.7))); break;
                default:   // everything in it keeps its contents
                    decl.AddRange([$"function static int {f}(input int {x});", .. top.In(), .. h.In(), $"  {n} = {x}; {i} = {x} & 7;", .. b.In(), $"  return {n};", "endfunction"]);
                    Add(d => [Mix($"{f}({Place(d)})")]); break;
            }
        }
        var own = c.With(locals: [(i, INT)]); var (first, rest, _) = Block(own, ["automatic ", "automatic ", "", "static "], false, 2, known); var a1 = Reg(INT);
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", $"  automatic int {n} = 0;", $"  automatic int {i} = {Place(c)};", .. first.In(), .. rest.In(), .. known.Where(_ => P(0.6)).SelectMany(k => k(own)).In(), $"  {a1.Name} <= {n};", "end"]);
        return Known(made, decl, items);
    }
}
