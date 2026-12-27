namespace RandomDesigns;

/// <summary>Classes, queues and maps that keep their contents, and interfaces with modports, functions and logic of their own.</summary>
public sealed partial class Gen
{
    /// <summary>A class with the name that its handles are declared with. New has the arguments of its constructor.</summary>
    sealed record Kind(string Name, List<(string Name, Ty Type)> Fields, List<Ty> New, bool Counts);

    /// <summary>Classes that share a first ancestor. All have get, which returns a Ret, and put, both with an argument of type Arg.</summary>
    sealed record Family(List<Kind> Kinds, Ty Arg, Vec Ret, List<string> Lines) { public Kind Root => Kinds[0]; }

    /// <summary>The value e with exactly the width of t.</summary>
    static string Cast(Vec t, string e) => $"{t.Word ?? t.W.ToString()}'({e})";

    /// <summary>What code outside of a module may use: no parameters of the module.</summary>
    T Outside<T>(Func<T> make)
    {
        var (a, b) = (modParams, maskParams); modParams = [.. pkgParams]; maskParams = [];
        try { return make(); } finally { (modParams, maskParams) = (a, b); }
    }

    static Vec Plain(Vec t) => t.Word is { } w && w.Contains('[') ? new Vec(t.W) : t;

    /// <summary>
    /// A few classes. Reads: signals that their methods may read. Inside a module they can have static variables, because
    /// each instance of the module has its own.
    /// </summary>
    Family Classes(bool inside, List<Sig> reads) => Outside(() =>
    {
        List<Kind> kinds = []; List<string> o = []; Ty arg = PackedType(); var ret = Plain(NewVec()); string rd = ret.Decl(), ad = arg.Decl();
        // A name for the type with its parameters, where each class has one.
        for (int k = 0, n = Between(1, 3); k < n; k++)
        {
            var b = k == 0 ? null : r.One(kinds); var name = New("ob"); List<(string Name, Ty Type)> own = Times(Between(1, 3), () => (New("f"), NewType())); List<(string, Ty)> known = [("a", arg)];
            string head = "", with = ""; var counts = inside && k == 0 && P(0.6);
            if (P(0.35))
            {
                var pn = Between(2, 40); var pt = new Vec(Width(), P(0.4)); head = $" #(parameter int N = {Between(1, 9)}, parameter type T = logic [3:0])"; with = $" #({pn}, {pt.Decl()})";
                own.Add((New("f"), new Vec(pt.W, pt.Signed, word: "T"))); known.Add(("N", INT)); counts &= knownFaults;   // C++ that doesn't compile
            }
            List<(string Name, Ty Type)> all = [.. own, .. b?.Fields ?? []]; Ctx At(List<(string, Ty)>? more = null) => new(reads, locals: [.. known, .. all, .. more ?? []]);
            List<Ty> args = Times(Between(0, 2), () => PackedType() is var t && (t.W <= 64 || knownFaults || P(0.1)) ? t : new Vec(Between(1, 64), P(0.4))); List<(string Name, Ty Type)> named = [.. args.Select((t, i) => ($"n{i}", t))];
            o.Add($"class {name}{head}{(b is null ? "" : $" extends {b.Name}")};");
            o.AddRange(own.Select(f => $"  {new Sig(f.Name, f.Type).Decl()} = {Init(f.Type)};"));
            if (counts) o.Add("  static int made = 0; int number = 0;");
            // Verilator 5.050 mostly refuses a default that reads an earlier argument, and loses the values of more than 64 bits for a call of super.new.
            o.Add($"  function new({Join(named.Select((x, i) => $"input {x.Type.Decl()} {x.Name} = {(P(0.3) ? Value(x.Type, 1, new Ctx([], locals: [.. known.Where(k => k.Item1 == "N"), .. named.Take(knownFaults || P(0.1) ? i : 0)])) : Init(x.Type))}"))});");
            if (b is not null && (b.New.Count > 0 || P(0.5))) o.Add($"    super.new({Join(b.New.Take(Between(0, b.New.Count)).Select(t => knownFaults || P(0.1) ? Value(t, 1, new Ctx([], locals: [.. named])) : named.Any(x => x.Type == t) ? named.First(x => x.Type == t).Name : Init(t)))});");
            if (counts) o.Add("    made++; number = made;");
            // Verilator 5.050 stores the elements of a pattern before it has read the others.
            foreach (var f in own) if (P(0.5)) o.Add($"    {(P(0.3) ? "this." : "")}{f.Name} = {Value(f.Type, 2, new Ctx([], locals: [.. named, .. all.Where(x => x != f || f.Type.Packed() || knownFaults)]))};");
            o.Add("  endfunction");
            if (b is null || P(0.7))
            {
                var c = At([("z", ret)]); o.AddRange([$"  virtual function {rd} get(input {ad} a);", $"    {rd} z = {Init(ret)};", .. Statements([new Sig("z", ret)], "=", c, 2).In(4)]);
                if (b is not null && P(0.7)) o.Add($"    z = {Cast(ret, "z ^ super.get(a)")};");
                o.AddRange(["    return z;", "  endfunction"]);
            }
            if (b is null || P(0.7))
            {
                var targets = all.Where(f => f.Type.Word() != "T").Select(f => new Sig(f.Name, f.Type)).ToList();
                o.Add($"  {(P(0.3) ? "virtual task" : "virtual function void").Replace("virtual task", "virtual function void")} put(input {ad} a);");
                if (b is not null && P(0.5)) o.Add($"    super.put({Value(arg, 1, At())});");
                o.AddRange(Statements(targets, "=", At(), 2).In(4)); o.Add("  endfunction");
            }
            if (counts) o.AddRange(["  static function int total();", "    return made;", "  endfunction"]);
            o.Add("endclass");
            var handle = name;
            if (with != "") { handle = name + "_t"; o.Add($"typedef {name}{with} {handle};"); }
            kinds.Add(new Kind(handle, [.. all.Select(f => (f.Name, f.Type is Vec { Word: "T" } v ? new Vec(v.W, v.Signed) : f.Type))], args, counts || b is { Counts: true }));
        }
        return new Family(kinds, arg, ret, o);
    });

    string Construct(Kind k, Ctx c) => $"new({Join(k.New.Take(Between(0, k.New.Count)).Select(t => Value(t, 1, c)))})";

    /// <summary>Whether objects of the kind k are also of the kind b.</summary>
    static bool Is(Kind k, Kind b) => b.Fields.All(k.Fields.Contains);

    /// <summary>Statements that change objects. All handles are set, before and after.</summary>
    List<string> Use(Family f, List<(string Name, Kind Kind)> hs, Ctx c)
    {
        var (h, k) = r.One(hs); var (g, l) = r.One(hs); var x = New("ob");
        switch (Pick("put", "put", "put", "new", "same", "copy", "field", "cast", "all"))
        {
            case "new": var of = r.One(f.Kinds.Where(m => Is(m, k)).ToList()); return of == k ? [$"{h} = {Construct(k, c)};"] : ["begin", $"  automatic {of.Name} {x} = {Construct(of, c)};", $"  {h} = {x};", "end"];
            case "same" when h != g && Is(l, k): return [$"{h} = {g};"];
            case "copy" when knownFaults ? Is(l, k) : l == k: return [$"{h} = new {g};"];
            case "field": var (n, t) = r.One(k.Fields); return Assign([new Sig($"{h}.{n}", t)], "=", c);
            case "cast": return ["begin", $"  automatic {l.Name} {x};", $"  if ($cast({x}, {h})) {x}.put({Value(f.Arg, 2, c)});", "end"];
            case "all":
                return ["begin", $"  automatic {f.Root.Name} {x}[$];", .. hs.Select(e => $"  {x}.push_{Pick("back", "front")}({e.Name});"), $"  foreach ({x}[i]) if ({x}[i] {Pick("!=", "==")} {g}) {x}[i].put({Value(f.Arg, 1, c)});", "end"];
            default: return [$"{h}.put({Value(f.Arg, 2, c)});"];
        }
    }

    List<(string, Ty)> FieldsOf(List<(string Name, Kind Kind)> hs) => [.. hs.SelectMany(h => h.Kind.Fields.Select(f => ($"{h.Name}.{f.Name}", f.Type)))];

    /// <summary>A function that makes objects, uses them and forgets them.</summary>
    (Fn, List<string>) ObjectFunction()
    {
        var f = Classes(false, []); modules.Insert(0, f.Lines);
        return Outside(() =>
        {
            List<Ty> args = Times(Between(1, 3), () => PackedType()); var name = New("of"); var rd = f.Ret.Decl(); var ls = Arguments(args); var c = new Ctx([], locals: ls);
            var hs = Times(Between(1, 3), () => (Name: New("h"), Kind: r.One(f.Kinds)));
            List<string> o = [$"function automatic {rd} {name}({Inputs(ls)});", $"  {rd} z = {Init(f.Ret)};", .. hs.Select(h => $"  {h.Kind.Name} {h.Name} = {Construct(h.Kind, new Ctx([]))};")];
            c = c.With(locals: [.. ls, ("z", f.Ret), .. FieldsOf(hs)]);
            for (var left = Between(2, 6); left > 0; left--)
            {
                List<string> body = Use(f, hs, c); var k = r.Fraction();
                o.AddRange(k < 0.3 ? [$"  if ({Bit(2, c)}) begin", .. body.In(4), "  end"] : k < 0.4 ? [$"  repeat ({Between(2, 4)}) begin", .. body.In(4), "  end"] : body.In());
                if (P(0.4)) o.Add($"  z = {Cast(f.Ret, $"(z << 1) ^ {r.One(hs).Name}.get({Value(f.Arg, 2, c)})")};");
            }
            // Only handles of related classes compare.
            var a = r.One(hs); if (P(0.4)) { var like = hs.Where(h => Is(h.Kind, a.Kind) || Is(a.Kind, h.Kind)).ToList(); o.Add($"  if ({a.Name} == {r.One(like).Name}) z = {Cast(f.Ret, "z + 1")};"); }
            o.AddRange([$"  return {Cast(f.Ret, "z ^ " + string.Join(" ^ ", hs.Select(h => $"{h.Name}.get({Value(f.Arg, 1, c)})")))};", "endfunction"]);
            return (new Fn(name, args, f.Ret), o);
        });
    }

    /// <summary>What a block at the rising edge may read. It runs before the registers change.</summary>
    static Ctx Early(List<Sig> sigs) => new(sigs.Where(x => (x.Src & Edges.p) == 0));

    /// <summary>Objects that live as long as the module. One clocked block, or a method that waits, uses them and writes registers.</summary>
    List<Sig> Objects(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        // In Verilator 5.050 a method that is called at an edge may read what others store at that edge, so methods that read signals run between the edges.
        var ins = sigs.Where(s => s.Kind == "in" && !s.T.Param()).ToList(); var outside = P(0.4) && ins.Count > 0; var slow = outside && !knownFaults; var at = slow ? Edges.T : Edges.P; var wait = slow ? " #4;" : "";
        var f = Classes(true, outside ? slow ? Settled(ins, Edges.T) : ins : []); decl.AddRange(f.Lines);
        var hs = Times(Between(1, 3), () => (Name: New("h"), Kind: r.One(f.Kinds))); decl.AddRange(hs.Select(h => $"{h.Kind.Name} {h.Name};"));
        List<Sig> made = Times(Between(1, 3), () => new Sig(New("r"), f.Ret, at)); decl.AddRange(made.Select(s => $"{s.Decl()} = {Init(s.T)};"));
        var c = slow ? new Ctx(Settled(sigs, Edges.T)) : Early(sigs); c.Locals = FieldsOf(hs); var root = f.Root; List<string> body = [];
        for (var left = Between(1, 4); left > 0; left--) { var u = Use(f, hs, c); body.AddRange(P(0.6) ? [$"if ({Bit(2, c)}) begin", .. u.In(), "end"] : u); }
        foreach (var s in made) body.Add($"{(P(0.3) ? $"if ({Bit(1, c)}) " : "")}{s.Name} <= {(P(0.7) ? $"{r.One(hs).Name}.get({Value(f.Arg, 2, c)})" : Value(s.T, 2, c))};");
        if (root.Counts)
        {
            var n = new Sig(New("r"), INT, at); made.Add(n); decl.Add($"int {n.Name} = 0;"); body.Add($"{n.Name} <= {(knownFaults && P(0.3) ? $"{root.Name}::made" : Pick($"{root.Name}::total()", $"{r.One(hs).Name}.number"))};");
        }
        var start = hs.Select(h => $"{h.Name} = {Construct(h.Kind, new Ctx([]))};").ToList();
        if (P(0.5)) items.Add(["initial begin", .. start.In(), "  forever begin", $"    @(posedge clk);{wait}", .. body.In(4), "  end", "end"]);
        else items.Add([$"always @(posedge clk) begin{wait}", $"  if ({hs[0].Name} == null) begin", .. start.In(4), "  end", .. body.In(), "end"]);
        return made;
    }

    // ---- queues and maps
    /// <summary>A queue that a clocked block fills and empties.</summary>
    List<Sig> Queue(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        Ty t = P(0.6) ? Plain(NewVec()) : P(0.3) && ustructs.Count > 0 ? r.One(ustructs) : PackedType(); var c = Early(sigs); string q = New("q"), v = New("v"), n = New("n"), et = t.Decl(); var room = Between(2, 12);
        decl.Add($"{et} {q}[$];"); List<Sig> made = []; Sig Reg(Ty x) { var s = new Sig(New("r"), x, Edges.P); made.Add(s); decl.Add($"{s.Decl()} = {Init(x)};"); return s; }
        List<string> body = [$"automatic {et} {v} = {Value(t, 2, c)};", $"automatic int {n} = 0;"]; var num = t as Vec; var d = c.With(locals: [(v, t)]); string Some() => Value(t, 1, d);
        string Put() => Pick($"{q}.push_back({v});", $"{q}.push_back({v});", $"{q}.push_front({v});", $"{q} = {{{q}, {v}}};", $"{q} = {{{v}, {q}}};", $"{q}.insert({q}.size() / 2, {v});");
        body.AddRange([$"if ({Bit(2, c)}) {Put()}", $"while ({q}.size() > {room}) {Pick($"void'({q}.pop_front());", $"void'({q}.pop_back());", $"{q}.delete({q}.size() - 1);", $"{q} = {q}[1:$];", $"{q} = {q}[0:$-1];")}"]);
        for (var left = Between(1, 4); left > 0; left--)
        {
            var u = New("u"); var k = Pick("pop", "pop", "change", "order", "find", "first", "sum", "most", "unique", "part", "same", "clear", "each"); var when = $"if ({q}.size() > {Between(0, 3)}) ";
            string All(string a) => $"foreach ({a}[i]) {n} = ({n} << 1) ^ ($countones({(t is Us s ? $"{a}[i].{s.Fields[0].Name}" : $"{a}[i]")}) + i);"; var con = num is null ? "" : Const(num.W, num.Signed);
            body.AddRange(k switch
            {
                "pop" => [$"if ({q}.size() > 0 && {Bit(1, c)}) {v} = {q}.pop_{Pick("front", "back")}();"],
                "change" => [$"if ({q}.size() > 1) {q}[{Pick("0", "1", "$", "$-1", $"{q}.size() - 1")}] = {Some()};"],
                // Verilator 5.050 takes negative numbers for the largest ones in `sort`, `min` and `max`.
                "order" when num is not null and not En && (!num.Signed || knownFaults) => [when + Pick($"{q}.reverse();", $"{q}.sort();", $"{q}.rsort();", $"{q}.sort with (item ^ {con});")],
                "order" => [$"{q}.reverse();"],
                "find" when num is not null and not En => ["begin", $"  automatic {et} {u}[$] = {q}.{Pick("find", "find_last", "find_first")} with (item {Pick(">", "<=", "!=", "==")} {con});", "  " + All(u), "end"],
                "first" when num is not null and not En => ["begin", $"  automatic int {u}[$] = {q}.{Pick("find_index", "find_first_index", "find_last_index")} with (item {Pick(">", "<=", "!=")} {con});", $"  if ({u}.size() > 0) {n} += {u}[0];", "end"],
                "sum" when num is not null and not En => [$"{n} ^= {q}.{Pick("sum", "xor", "or", "sum")} with (32'(item));"],
                "most" when num is not null and not En && (!num.Signed || knownFaults) => ["begin", $"  automatic {et} {u}[$] = {q}.{Pick("min", "max")}();", $"  if ({u}.size() > 0) {v} = {u}[0];", "end"],
                "unique" when num is not null and not En => ["begin", $"  automatic {et} {u}[$] = {q}.unique();", $"  {n} += {u}.size();", "end"],
                // Verilator 5.050 crashes or adds elements where the slice is empty.
                "part" => ["begin", $"  automatic {et} {u}[$];", $"  {(knownFaults ? "" : $"if ({q}.size() > 2) ")}{u} = {q}[{Pick("1:$", "0:1", "$-1:$", "2:4")}];", $"  {u} = {{{u}, {v}, {u}}};", "  " + All(u), "end"],
                "same" => ["begin", $"  automatic {et} {u}[$] = {q};", $"  {u}.push_back({v});", $"  if ({u} != {q}) {n}++;", $"  if ({n} > 5) {u}.delete();", $"  {n} += {u}.size();", "end"],
                "clear" => [$"if ({q}.size() == {room} && {Bit(1, c)}) {Pick($"{q}.delete();", $"{q} = {{}};")}"],
                _ => [All(q)],
            });
        }
        Sig a = Reg(t), b = Reg(INT); body.AddRange([$"if ({q}.size() > 0) {a.Name} <= {q}[{Pick("0", "$", $"{q}.size() - 1")}];", $"{b.Name} <= {n} + {q}.size();"]);
        if (P(0.5)) { var s = Reg(t); body.Add($"{s.Name} <= {v};"); }
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", .. body.In(), "end"]);
        // Logic can read a register that a queue filled, but not the queue: simulators differ on what wakes it.
        return Known(made, decl, items);
    }

    /// <summary>The signals that expressions can read, and a word for each of the others.</summary>
    List<Sig> Known(List<Sig> made, List<string> decl, List<List<string>> items) => [.. made, .. made.Where(s => !s.T.Packed()).ToList().Select(s => Folded(s, decl, items))];

    /// <summary>A map that a clocked block fills and empties. The key is a number, text or a structure.</summary>
    List<Sig> Map(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        Ty t = P(0.6) ? Plain(NewVec()) : PackedType(); var c = Early(sigs); string m = New("m"), k = New("k"), n = New("n"), v = New("v"), et = t.Decl(); List<Sig> made = [];
        var text = P(0.2); Ty? kt = text ? null : P(0.25) && structs.Count > 0 ? r.One(structs) : enums.Count > 0 && P(0.3) ? r.One(enums) : Pick<Ty>(INT, new Vec(Width()), new Vec(Width(), true), BYTE); var kd = kt?.Decl() ?? "string"; var queues = P(0.25);
        string Key() => text ? $"$sformatf(\"%0d\", {Value(new Vec(4), 2, c)})" : kt is En or St ? Value(kt, 2, c) : $"{Cast((Vec)kt!, $"{Value(new Vec(Between(2, 5)), 2, c)} * {Between(1, 99)}")}";
        decl.Add($"{et} {m}[{kd}]{(queues ? "[$]" : "")};"); Sig Reg(Ty x) { var s = new Sig(New("r"), x, Edges.P); made.Add(s); decl.Add($"{s.Decl()} = {Init(x)};"); return s; }
        List<string> body = [$"automatic {kd} {k} = {Key()};", $"automatic {et} {v} = {Value(t, 2, c)};", $"automatic int {n} = 0;"];
        Sig a = Reg(t), b = Reg(INT); var get = queues ? $"{m}[{k}][{Pick("0", "$")}]" : $"{m}[{k}]";
        body.Add($"if ({Bit(2, c)}) {(queues ? $"{m}[{k}].push_{Pick("back", "front")}({v});" : $"{m}[{k}] = {v};")}"); body.Add($"if ({m}.num() > {Between(3, 20)}) {m}.delete();");
        for (var left = Between(1, 4); left > 0; left--)
        {
            var x = New("k"); var mix = t is Vec && !queues ? $"$countones({m}[{x}])" : queues ? $"{m}[{x}].size()" : "3";
            // Structures as keys have no order that the standard gives. Verilator 5.050 orders negative keys last.
            var ordered = kt is not St && (knownFaults || kt is not Vec { Signed: true });
            body.AddRange(Pick("key", "delete", "count", "walk", "last", "each", "step") switch
            {
                "key" => [$"{k} = {Key()};"],
                "delete" => [$"if ({m}.exists({k}) && {Bit(1, c)}) {m}.delete({k});"],
                "walk" when ordered => ["begin", $"  automatic {kd} {x};", $"  if ({m}.first({x})) do {n} = {n} * 3 + {mix}; while ({m}.next({x}));", "end"],
                "last" when ordered => ["begin", $"  automatic {kd} {x};", $"  if ({m}.{Pick("last", "first")}({x})) begin {n} += {mix}; {k} = {x}; end", "end"],
                // Verilator 5.050 finds no neighbor of a key that isn't in the array.
                "step" when ordered => ["begin", $"  automatic {kd} {x} = {k};", $"  if ({(knownFaults ? "" : $"{m}.exists({x}) && ")}{m}.{Pick("prev", "next")}({x})) {n} += {mix};", "end"],
                "each" => [$"foreach ({m}[{x}]) {n} += {mix} + 1;"],
                _ => [$"{n} += {m}.{Pick("num", "size")}();"],
            });
        }
        body.AddRange([$"if ({m}.exists({k})) {a.Name} <= {get};", $"{b.Name} <= {n} + {m}.num();"]);
        if (queues) body[^2] = $"if ({m}.exists({k}) && {m}[{k}].size() > 0) {a.Name} <= {get};";
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", .. body.In(), "end"]);
        return Known(made, decl, items);
    }

    // ---- interfaces
    /// <summary>
    /// An interface with a sender and a receiver that are modules of their own. The sender's registers and the receiver's
    /// answer go through modports. The interface has a function and a register too, and there can be an array of it.
    /// </summary>
    List<Sig> Buses(List<Sig> sigs, List<string> decl, List<List<string>> items) 
    {
        string bi = New("bi"), tx = New("tm"), rx = New("rm"), b = New("b"); Ty dt = NewType(), at = PackedType(); var ft = Plain(NewVec()); var wide = Between(1, 40); var set = Between(1, 40); var n = Pick(0, 0, 2, 3, 5); var args = Pick("", ", input logic clk");
        var (xt, yt) = (PackedType(), PackedType()); var virt = P(0.4); var vt = PackedType(); var mods = P(0.7); var wc = new Vec(wide); var gen = P(0.3) && (n == 0 || knownFaults);
        Outside(() =>
        {
            // The width N differs between uses, so its default is what the code inside sees.
            Ctx In(string p, params (string, Ty)[] more) => new([], locals: [($"{p}d", dt), ($"{p}go", new Vec(1)), .. more]);
            var fc = In("", ("a", at));
            modules.Insert(0, [$"interface {bi} #(parameter int N = {wide}) (input logic ck);", $"  {new Sig("d", dt).Decl()} = {Init(dt)};", "  logic go = 0;", $"  {at.Decl()} back;", $"  {vt.Decl()} mark = {Init(vt)};", "  logic [N-1:0] count = 0;",
                $"  function automatic {ft.Decl()} mix(input {at.Decl()} a);", $"    return {Cast(ft, Expr(3, fc).E)};", "  endfunction",
                $"  always_ff @(posedge ck) if (go) count <= count + {Pick("1", "N'(3)", "1'b1")};",
                "  modport send(output d, go, input back, count, ck, import mix);", "  modport take(input d, go, count, ck, output back, import mix);", "endinterface"]);
            List<string> regs = [$"always_ff @(posedge b.ck) begin", .. Statements([new Sig("b.d", dt)], "<=", new Ctx([], locals: [("x", xt), ("b.d", dt), ("b.back", at)]), 2).In(), $"  b.go <= {Bit(2, new Ctx([], locals: [("x", xt), ("b.back", at), ("b.go", new Vec(1))]))};", "end"];
            modules.Insert(1, [$"module {tx} ({(gen ? "interface" : bi + (mods ? ".send" : ""))} b, input {xt.Decl()} x, output {ft.Decl()} y);", .. regs.In(), $"  always_comb y = b.mix({Value(at, 2, new Ctx([], locals: [("x", xt)]))});", "endmodule"]);
            var rc = In("b.", ("x", yt)); List<string> body = P(0.5) ? [$"  assign b.back = {Value(at, 3, rc)};"] : ["  always_comb begin", $"    b.back = {Value(at, 2, rc)};", .. Statements([new Sig("b.back", at)], "=", rc, 2).In(4), "  end"];
            modules.Insert(2, [$"module {rx} ({bi}{(mods ? ".take" : "")} b, input {yt.Decl()} x, output {ft.Decl()} y, output logic [31:0] z);", .. body, "  always_comb y = b.mix(b.back);", "  assign z = 32'(b.count) ^ $bits(b.count);", "endmodule"]); return 0;
        });
        // Verilator 5.050 refuses parameters of an interface that a port takes as "interface", and two instances with such a port.
        var c = new Ctx(sigs.Where(s => (s.Src & Edges.AtOnce) == 0)); var many = Math.Max(n, 1); string all = n == 0 ? "" : $"[{n}]", x = New("y"), y = New("y"), z = New("y"), g = New("g"); string pw = P(0.5) && (!gen || knownFaults) ? $" #({set})" : "";
        decl.AddRange([$"{bi}{pw} {b}{all}(clk);", $"{ft.Decl()} {x} [{many}], {y} [{many}];", $"logic [31:0] {z} [{many}];"]);
        List<Sig> made = []; var bx = new Sig(New("x"), xt); var by = new Sig(New("x"), yt); decl.AddRange([$"{bx.Decl()};", $"{by.Decl()};"]);
        items.Add([$"assign {bx.Name} = {Value(xt, 2, c)};"]); items.Add([$"assign {by.Name} = {Value(yt, 2, c)};"]); var src = Edges.P | c.Sources();
        List<string> One(string at, string i) =>
            [$"{tx} {New("u")}(.b({b}{at}{(gen && mods ? ".send" : "")}), .x({bx.Name}), .y({x}[{i}]));", $"{rx} {New("u")}(.b({b}{at}{(mods && P(0.3) ? ".take" : "")}), .x({by.Name}), .y({y}[{i}]), .z({z}[{i}]));"];
        if (n == 0) foreach (var l in One("", "0")) items.Add([l]);
        else if (P(0.6)) items.Add([$"for (genvar {g} = 0; {g} < {n}; {g}++) begin : {New("gb")}", .. One($"[{g}]", g).In(), "end"]);
        else for (var i = 0; i < n; i++) foreach (var l in One($"[{i}]", i.ToString())) items.Add([l]);
        foreach (var (name, t) in new (string, Ty)[] { (x, ft), (y, ft), (z, new Vec(32)) }) made.Add(new Sig(name, new Ua(many, t), src));
        var pick = b + (n == 0 ? "" : $"[{r.Below(n)}]"); made.Add(new Sig($"{pick}.d", dt, Edges.P)); made.Add(new Sig($"{pick}.back", at, src));
        if (virt)   // a class or a block that reaches the interface through a handle
        {
            string vi = New("vi"), h = New("dr"); var same = knownFaults; var s = new Sig(New("r"), dt, same ? Edges.P : Edges.N); decl.Add($"{s.Decl()} = {Init(dt)};"); made.Add(s); made.Add(new Sig($"{pick}.mark", vt, same ? Edges.P : Edges.T)); var type = $"virtual {bi}{(pw == "" ? "" : pw)}";
            // Verilator 5.050 also shows others at the same edge what is stored through a handle, so that happens between the edges.
            var early = same ? Early(sigs) : new Ctx(Settled(sigs, Edges.T)); var between = same ? "" : "#4; ";
            // Verilator 5.050 sometimes reads what the sender stores at the same edge, so the handle reads it at the other edge.
            void Load(string handle, string when) { if (!same) items.Add([$"always @(negedge clk) {when}{s.Name} <= {handle}.d;"]); }
            if (P(0.5))
            {
                decl.AddRange([$"class {h};", $"  {type} v;", $"  function new({type} v); this.v = v; endfunction", $"  function void mark(input {vt.Decl()} a); v.mark <= a; endfunction", $"  function {ft.Decl()} mix(input {at.Decl()} a); return v.mix(a); endfunction", "endclass", $"{h} {vi} = new({pick});"]);
                var w = new Sig(New("r"), ft, Edges.P); decl.Add($"{w.Decl()} = {Init(ft)};"); made.Add(w);
                string mark = $"  if ({Bit(2, early)}) {vi}.mark({Value(vt, 2, early)});", get = $"  {s.Name} <= {vi}.v.d;";
                if (knownFaults) items.Add(["always @(posedge clk) begin", mark, get, $"  {w.Name} <= {vi}.mix({Value(at, 2, early)});", "end"]);
                else
                {
                    // Verilator 5.050 sometimes reads the value here that a nonblocking store of the same edge gives.
                    s.Src = w.Src = Edges.N;
                    items.Add([$"always @(posedge clk) begin {between}", mark, "end", "always @(negedge clk) begin", get, $"  {w.Name} <= {vi}.mix({Value(at, 2, new Ctx(Settled(sigs, Edges.n)))});", "end"]);
                }
            }
            else { decl.Add($"{type} {vi} = {pick};"); items.Add([$"always @(posedge clk) begin {between}", $"  if ({Bit(2, early)}) {vi}.mark <= {Value(vt, 2, early)};", .. same ? new[] { $"  if ({vi}.go) {s.Name} <= {vi}.d;" } : [], "end"]); Load(vi, $"if ({vi}.go) "); }
        }
        return [.. made, .. made.Where(s => !s.T.Packed()).ToList().Select(s => Folded(s, decl, items))];
    }
}
