namespace RandomDesigns;

/// <summary>Functions, combinational logic, modules and instances.</summary>
public sealed partial class Gen
{
    static List<(string, Ty)> Arguments(List<Ty> types) => [.. types.Select((t, i) => ($"a{i}", t))];
    static string Inputs(List<(string Name, Ty Type)> args) => Join(args.Select(a => $"input {a.Type.Decl()} {a.Name}"));

    (Fn, List<string>) Function(List<Sig> sigs)
    {
        var name = New("fn"); var args = Times(Between(1, 3), () => PackedType()); var ret = PackedType(); var f = new Fn(name, args, ret); var ls = Arguments(args);
        var c = new Ctx(sigs.Count > 0 && P(0.25) ? [r.One(sigs)] : [], locals: ls);
        List<string> o = [$"function automatic {ret.Decl()} {name}({Inputs(ls)});", $"  {ret.Decl()} res = {Value(ret, 2, c)};"];
        c = c.With(locals: [.. ls, ("res", ret)]);
        o.AddRange(Statements([new Sig("res", ret)], "=", c, 2).In());
        if (P(0.2)) o.Add($"  if ({Bit(2, c)}) return {Value(ret, 2, c)};");
        f.Reads = [.. c.Read.Values];
        o.Add("  return res;"); o.Add("endfunction"); return (f, o);
    }

    (Fn, List<string>) TaskWithOutput()
    {
        var name = New("tk"); var args = Times(Between(1, 3), () => PackedType()); var ret = P(0.4) ? new Vec(32, true, word: "int") : null; var t = PackedType();
        var ls = Arguments(args); var c = new Ctx([], locals: ls);
        List<string> o = [$"{(ret is null ? "task automatic" : "function automatic int")} {name}({Inputs(ls)}, {Pick("output", "inout")} {t.Decl()} z);", $"  z = {Value(t, 2, c)};"];
        o.AddRange(Statements([new Sig("z", t)], "=", c.With(locals: [.. ls, ("z", t)]), 2).In());
        if (ret is null) o.Add("endtask"); else { o.Add("  return 1;"); o.Add("endfunction"); }
        return (new Fn(name, args, ret, t), o);
    }

    /// <summary>One group of combinational targets: new signals and items (kind of block, lines, what it reads).</summary>
    (List<Sig>, List<(string Kind, List<string> Body, List<string>? Reads)>) Comb(Mod m, List<Sig> sigs)
    {
        var c = new Ctx(sigs, m.Funcs); var q = r.Fraction(); List<Sig> made; var items = new List<(string Kind, List<string> Body)>();
        double pieces = 0.28 + 0.2 * style["pieces"], loops = 0.28 + 0.2 * style["pieces"] + 0.15 * style["genfor"];
        if (q < 0.28)   // one continuous assignment
        {
            var name = New("w"); var s = new Sig(name, NewType(true)); var depth = Between(1, 5); var it = $"assign {name} = {Value(s.T, depth, c)};"; items.Add(("assign", [it])); made = [s];
            if (On("genif", 0.4))
            {
                var k = Pick(8, 9, 12, 13, 16, 34); var other = $"always_comb {name} = {Value(s.T, 2, c)};"; string n1 = New("gb"), n2 = New("gb");
                items = [("gen", P(0.5) ? [$"if (W >= {k}) begin : {n1}", "  " + it, $"end else begin : {n2}", "  " + other, "end"]
                    : ["case (W)", $"  {k}, {k + 1}: begin : {n1}", "    " + it, "  end", $"  default: begin : {n2}", "    " + other, "  end", "endcase"])];
            }
        }
        else if (q < pieces)   // pieces that may read earlier pieces
        {
            var t = NewType();
            while (t is Un || t is Vec v0 && (v0.W < 2 || v0.Word is not null)) t = NewType();
            var s = new Sig(New("x"), t); List<(string Name, Ty Type)> ps, done = [];
            if (t is Several a) ps = [.. Enumerable.Range(0, a.N).Select(i => ($"{s.Name}[{a.At(i)}]", a.E))];
            else if (t is Fielded f) ps = [.. f.Fields.Select(x => ($"{s.Name}.{x.Name}", x.Type))];
            else
            {
                var v = (Vec)t; var cuts = new SortedSet<int>(Times(Between(1, 3), () => Between(1, v.W - 1))) { 0, v.W }.ToList();
                ps = [.. cuts.Zip(cuts.Skip(1)).Select(x => (s.Name + v.Part(x.Second - 1, x.First), (Ty)new Vec(x.Second - x.First)))];
            }
            r.Shuffle(ps); var process = P(0.3);
            foreach (var (n, x) in ps)
            {
                var cc = c.With(locals: P(0.6) ? [.. done] : []);
                if (done.Count > 0 && P(0.5)) cc.Loops = [];
                var text = Value(x, Between(1, 3), cc);
                items.Add(process ? ("comb", [$"{n} = {text};"]) : ("assign", [$"assign {n} = {text};"]));
                done.Add((n, x));
            }
            made = [s];
        }
        else if (q < loops)   // generate loop, maybe a chain
        {
            var n = Pick(2, 3, 4, 8); var v = New("g"); Several t = P(0.6) ? new Pk(n, Pick(1, 2, 8, 9, 33, 65)) : new Ua(n, Element());
            Range(t); var s = new Sig(New("y"), t); var el = $"{s.Name}[{t.At(v)}]"; var c2 = c.With(loops: [(v, n)]);
            var nm = New("gb"); var chain = P(0.5); var body = Value(t.E, 3, c2); var head = $"for (genvar {v} = 0; {v} < {n}; {v}++) begin : {nm}";
            List<string> lines;
            if (chain) { var a = Value(t.E, 2, c2.With(locals: [($"{s.Name}[{v}-1+{t.Off}]", t.E)])); lines = [head, $"  if ({v} == 0) assign {el} = {Value(t.E, 2, c)};", $"  else assign {el} = {a};", "end"]; }
            else lines = [head, $"  {(P(0.5) ? "always_comb" : "assign")} {el} = {body};", "end"];
            items = [("gen", lines)]; made = [s];
        }
        else   // a block
        {
            made = Times(Pick(1, 1, 2, 3), () => { var n = pre + New("c"); return new Sig(n, NewType(true)); });
            List<string> body = [.. made.Select(s => $"{s.Name} = {Value(s.T, Pick(0, 0, 1, 2), c)};")];
            var c2 = P(0.6) ? c.With(sigs: [.. sigs, .. made]) : c; var depth = Between(1, 3);
            body.AddRange(Statements(made, "=", c2, depth, Between(1, 4)));
            foreach (var s in made) c.Read.Remove(s.Name);
            var kind = m.Funcs.Any(f => f.Reads.Count > 0) || P(0.5) ? "comb" : Pick("star", "list");
            if (kind != "comb" && c.Read.Count == 0) kind = "comb";
            if (kind == "list" && !c.Read.Values.All(s => s.T.Packed())) kind = "star";   // an event can't be a whole unpacked variable
            items = [(kind, body)];
        }
        var src = c.Sources();
        foreach (var s in made) s.Src = src;
        List<string> reads = [.. c.Read.Keys];
        return (made, [.. items.Select(i => (i.Kind, i.Body, (List<string>?)reads))]);
    }

    List<string> Block(string kind, List<string> body, List<string>? reads)
    {
        if (kind is "assign" or "gen") return body;
        var head = kind == "comb" || four || plain ? "always_comb" : kind == "star" ? Pick("always @*", "always @(*)")
            : "always @(" + string.Join(Pick(" or ", ", "), [.. reads!, "t0"]) + ")";   // t0 runs it once, whatever happens at time 0
        return [head + " begin", .. body.In(), "end"];
    }

    Mod Module(string name, List<Mod> children, bool top = false)
    {
        var m = new Mod(name); W = Pick(8, 8, 12, 16, 33, 70); modParams = []; maskParams = [];
        List<string> ports = [$"parameter int W = {W}"];
        if (On("params", 0.7)) { var w = Between(3, 40); var s = P(0.3); modParams.Add(("P0", w, s)); ports.Add($"parameter logic {(s ? "signed " : "")}[{w - 1}:0] P0 = {Const(w)}"); }
        if (On("params", 0.7)) { var w = Pick(3, 4, 5, 8); maskParams.Add(("M0", w)); ports.Add($"parameter logic [{w - 1}:0] M0 = {Mask(w)}"); }
        m.Params = [.. modParams]; m.Masks = [.. maskParams]; m.W = W;
        modParams = [.. modParams, .. pkgParams]; m.Funcs.AddRange(pkgFuncs);
        var k0 = Between(2, 5); List<Sig> ins = [.. Enumerable.Range(0, k0).Select(i => new Sig($"in{i}", NewType(true), Edges.P | Edges.N, "in"))];
        List<string> decl = [], consts = [], inside = []; List<List<string>> items = []; List<(Fn, List<string>)> pure = [];
        var bus = On("iface", 0.5) ? New("b") : null;
        var port = !top && On("iface", 0.5);   // the inputs and outputs come in an interface
        if (port) foreach (var s in ins) s.Name = "p." + s.Name;
        List<(Sig S, char Dom)> regs = [];
        for (int i = 0, n = Math.Max(2, (int)(Between(2, 7) * size)); i < n; i++)
        {
            var dom = On("neg", 0.25) ? 'N' : On("div", 0.25) ? 'D' : On("gate", 0.3) ? 'G' : use2 && On("clk2", 0.4) ? 'Q' : 'P';
            Ty t;
            if (delay == "" && On("mem", 0.25)) { var words = Pick(32, 64, 64, 100, 256); t = new Ua(words, Element()); }
            else t = delay != "" ? PackedType(true) : NewType(true);
            var n0 = (bus is not null && P(0.5) ? bus + "." : "") + New("r");
            regs.Add((new Sig(n0, t, delay != "" ? Edges.None : dom switch { 'N' => Edges.N, 'D' => Edges.D, 'Q' => Edges.Q, _ => Edges.P }, "reg"), dom));
        }
        var waits = Times(On("process", 0.6) && delay == "" ? Between(1, 3) : 0, () => { var n = New("z"); return new Sig(n, PackedType(), kind: "wait"); });
        var counts = Times(On("assert", 0.6) ? Between(1, 4) : 0, () => new Sig(New("ac"), INT, delay != "" ? Edges.None : Edges.N, "count"));
        var doms = regs.Select(x => x.Dom).ToHashSet();

        // Declares s here or, if its name says so, in this module's interface.
        void Declare(Sig s, string tail)
        {
            if (bus is not null && s.Name.StartsWith(bus + ".")) inside.Add((new Sig(s.Name[(bus.Length + 1)..], s.T).Decl() + tail).Replace("[W-1:0]", $"[{W}-1:0]"));
            else decl.Add(s.Decl() + tail);
        }
        var start = new Dictionary<string, string>();
        foreach (var (s, _) in regs) start[s.Name] = Init(s.T);
        foreach (var (s, _) in regs) if (Unset(s.T)) { start[s.Name] = Zero(s.T); Declare(s, ";"); } else Declare(s, $" = {start[s.Name]};");
        foreach (var s in counts) { decl.Add($"int {s.Name} = 0, {s.Name}_n = 0, {s.Name}_c = 0;"); items.Add([$"always @(negedge clk) {s.Name} <= {delay}{s.Name}_c;"]); }   // Verilator 5.050 runs actions too early
        for (var left = On("task", 0.6) ? Between(1, 2) : 0; left > 0; left--) { var (f, t) = TaskWithOutput(); m.Funcs.Add(f); items.Add(t); }
        for (var left = On("func") ? 2 : 0; left > 0; left--)
        {
            var (f, t) = Function([.. ins.Where(s => s.T.Packed())]); m.Funcs.Add(f); items.Add(t);
            if (f.Reads.Count == 0 && P(0.7)) pure.AddRange(Enumerable.Repeat((f, t), Pick(1, 1, 2)));
        }
        var ties = On("tied") ? Tied(decl, items) : []; m.Ties = ties;
        if (!four) items.AddRange(TiedWrites("", m));
        List<Fn> own = [];
        if (On("text", 0.6)) { var (f, t) = TextFunction(); own.Add(f); items.Add(t); }
        if (On("containers", 0.6)) { var (f, t) = ContainerFunction(); own.Add(f); items.Add(t); }
        if (On("objects", 0.6)) { var (f, t) = ObjectFunction(); own.Add(f); items.Add(t); }
        own.AddRange(m.Funcs.Where(f => f.Out is null && f.Name.StartsWith("fn") && !f.Name.Contains("::") && !pkgFuncs.Contains(f)).ToList());
        m.Funcs.AddRange(own.Where(f => !m.Funcs.Contains(f)).ToList());
        // f reads signals only through always_comb and assign, see Comb
        List<Sig> sigs = [.. ins, .. regs.Select(x => x.S), .. counts, .. ties];
        if (!top && On("hier", 0.4)) { m.Up = true; sigs.Add(new Sig(Pick("t.", "$root.t.") + "s0", new Vec(64), Edges.P | Edges.N, "up")); }
        foreach (var s in waits)   // the code comes later, when all signals are known
        {
            s.Wait = ProcessKind(); s.Src = s.Wait.Last switch { 'P' => Edges.P, 'N' => Edges.N, _ => Edges.T }; m.Late |= s.Wait.Last == 'T'; decl.Add($"{s.Decl()} = {Init(s.T)};");
        }
        sigs.AddRange(waits);
        if (doms.Contains('D'))
        {
            decl.Add("logic dclk = 0;"); decl.Add("logic [1:0] dcnt = 0;");
            items.Add(P(0.5) ? ["always @(posedge clk) dclk <= ~dclk;"] : ["always_ff @(posedge clk) begin", "  dcnt <= dcnt + 1;", "  dclk <= dcnt[1];", "end"]);
        }
        var blocks = Math.Max(2, (int)(Between(2, 7) * size)); List<(string Kind, List<string> Body, List<string>? Reads)?> combs = []; List<Mod> kids = [.. children];
        var latchOk = style["latch"] > 0.4 && !sampled; var ck = m.Clocks = NewClocks(m, doms, decl, items, latchOk);
        sigs.AddRange(ck.Data);
        for (var k = 0; k < blocks; k++)
        {
            if (kids.Count > 0 && On("inst", 0.5) || kids.Count > 0 && k == blocks - 1)
            {
                var ch = r.One(kids);
                for (var left = Pick(1, 1, 2, 3); left > 0; left--) sigs.AddRange(Instance(ch, sigs, decl, items, m, doms));
                if (P(0.5)) kids.Remove(ch);
                continue;
            }
            if (latchOk && P(0.12)) { sigs.Add(Latch(sigs, regs, decl, items)); m.Latch = true; continue; }
            if (On("partial", 0.15))
            {
                var pr = regs.Where(x => x.Dom == 'P' && x.S.T is Vec).Select(x => x.S).ToList();
                if (pr.Count >= 2)
                {
                    var two = r.Some(pr, 2); var n = New("h"); var s = new Sig(n, NewVec(), Edges.P); decl.Add($"{s.Decl()} = {Init(s.T)};");
                    items.Add([$"{(four || plain ? "always_comb" : $"always @({two[0].Name})")} {s.Name} = {Value(s.T, 2, new Ctx(two))};"]); sigs.Add(s); continue;
                }
            }
            if (delay == "" && (top || knownFaults) && On("objects", 0.25)) { var of = Objects(sigs, decl, items); sigs.AddRange(of); m.Late |= of.Any(s => (s.Src & Edges.T) != 0); continue; }
            if (delay == "" && On("stores", 0.35)) { sigs.AddRange(P(0.5) ? Queue(sigs, decl, items) : Map(sigs, decl, items)); continue; }
            if (delay == "" && On("rows", 0.3)) { sigs.AddRange(Rows(sigs, decl, items)); continue; }
            if (On("nets", 0.12)) { sigs.AddRange(Nets(sigs, decl, items)); continue; }
            if (On("gates", 0.2)) { if (latchOk && P(0.4)) { sigs.Add(Stored(sigs, decl, items)); m.Latch = true; } else sigs.AddRange(Gates(sigs, decl, items)); continue; }
            if (delay == "" && On("scratch", 0.3)) { sigs.AddRange(Scratch(sigs, decl, items)); continue; }
            if (delay == "" && On("constraints", 0.12)) { sigs.AddRange(Constraints(sigs, decl, items)); continue; }
            if (delay == "" && On("streams", 0.15)) { sigs.AddRange(Streams(sigs, decl, items)); continue; }
            if (delay == "" && On("events", 0.15)) { sigs.AddRange(Events(sigs, decl, items)); m.Late = true; continue; }
            if (delay == "" && On("patterns", 0.15)) { sigs.AddRange(Patterns(sigs, decl, items)); continue; }
            if (delay == "" && On("texts", 0.15)) { sigs.AddRange(Texts(sigs, decl, items)); continue; }
            if (delay == "" && On("reals", 0.12)) { sigs.AddRange(Reals(sigs, decl, items)); continue; }
            if (delay == "" && On("tables", 0.12)) { sigs.AddRange(Tables(sigs, decl, items)); continue; }
            if (delay == "" && On("buses", 0.3)) { var of = Buses(sigs, decl, items); sigs.AddRange(of); m.Late |= of.Any(s => (s.Src & Edges.T) != 0); m.Low = true; continue; }   // the clock goes on through a port of the interface, which is an edge at time 0
            if (delay == "" && On("waits", 0.25)) { sigs.AddRange(Waiting(sigs, decl, items)); continue; }
            if (delay == "" && On("drives", 0.25)) { sigs.AddRange(Drives(sigs, decl, items)); continue; }
            if (delay == "" && On("far", 0.25)) { sigs.AddRange(Far(sigs, decl, items)); continue; }
            if (On("decided", 0.25)) { sigs.AddRange(Decided(sigs, decl, items)); continue; }
            if (On("knots", 0.35)) { sigs.AddRange(Knot(sigs, decl, items)); continue; }
            if (delay == "" && On("writers", 0.3)) { sigs.AddRange(Writers(sigs, decl, items, latchOk)); continue; }
            pre = bus is not null && P(0.3) ? bus + "." : "";
            var (made, its) = Comb(m, sigs);
            foreach (var s in made) Declare(s, ";");
            sigs.AddRange(made); foreach (var i in its) combs.Add(i);
        }
        if (top && delay == "" && On("many", 0.12)) sigs.Add(Many(sigs, decl, items, latchOk));
        if (delay == "" && !four && !plain)
        {
            if (On("fields", 0.5)) sigs.Add(FieldsWithBlocks(m, sigs, decl, items));
            if (On("choices", 0.7)) sigs.AddRange(Elements(sigs, decl, items));
            if (latchOk && (top || knownFaults) && On("forces", 0.6)) { sigs.AddRange(Forces(sigs, decl, items)); m.Latch = true; }   // they change at the edge itself
        }
        if (latchOk && delay == "" && style["import"] > 0.5 && On("calls", 0.8))
            for (var left = Between(1, 3); left > 0; left--) { sigs.AddRange(Calls(sigs, decl, items)); m.Latch = true; }   // its variables change at the edge itself, like open latches
        if (m.Late) foreach (var s in sigs) if (s.Name.StartsWith('l') && (s.Src & Edges.AtOnce) != 0) s.Src |= Edges.T;
        // Join blocks that belong to different levels, so that whole blocks look like a loop.
        // They keep their order: always_comb doesn't run again for what it writes itself (IEEE 1800-2023 9.2.2.2.1), so it may read only what it has written before.
        var cb = Enumerable.Range(0, combs.Count).Where(i => combs[i]!.Value.Kind == "comb").ToList(); var parts = cb.ToDictionary(i => i, i => new SortedDictionary<int, List<string>> { [i] = combs[i]!.Value.Body });
        while (cb.Count > 1 && On("merge", 0.6))
        {
            var two = r.Some(cb, 2); int a = two.Min(), b = two.Max();
            foreach (var (i, lines) in parts[a]) parts[b][i] = lines;
            combs[b] = ("comb", [.. parts[b].Values.SelectMany(l => l)], null); combs[a] = null; cb.Remove(a);
        }
        foreach (var x in combs)
        {
            if (x is not { } b) continue;
            if (b.Kind == "comb" && On("hoist", 0.4) && !b.Body.Any(l => l.Contains("tk")))   // a function can't call a task
            {
                var f = New("do"); items.Add([$"function automatic void {f}();", .. b.Body.In(), "endfunction"]); b = ("comb", [$"{f}();"], null);
            }
            items.Add(Block(b.Kind, b.Body, b.Reads));
        }
        Registers(m, regs, start, sigs, ties, doms, decl, items);
        foreach (var s in waits) foreach (var i in Process(s, sigs)) if (i.Count == 1) decl.Add(i[0]); else items.Add(i);
        foreach (var s in counts) items.AddRange(Assertion(s, sigs, top));
        if (!four && delay == "" && On("reports", 0.7)) Reports(ck, sigs, decl, items);
        // Outputs: some are registers, some logic of everything not read yet.
        List<Sig> outs = []; var oc = new Ctx(sigs);
        for (int i = 0, n = size >= 1 ? Between(2, 5) : Between(0, 2); i < n; i++) { var t = NewType(); outs.Add(new Sig($"o{i}", t, Edges.P | Edges.N)); items.Add([$"assign o{i} = {Value(t, 3, oc)};"]); }
        var all = string.Join(" ^ ", sigs.Where(s => s.Kind is not ("in" or "up") && s.T.Packed()).Select(s => $"32'({(P(0.2) ? "^" : "")}{s.Name})"));
        outs.Add(new Sig("oh", new Vec(32), Edges.P | Edges.N)); items.Add([$"assign oh = {(all == "" ? "0" : all)};"]);
        if (port) foreach (var i in items[^outs.Count..]) i[0] = "assign p.o" + i[0]["assign o".Length..];
        m.Ins = ins; m.Outs = outs; m.Own = own;
        m.Inner = [.. sigs.Where(s => s.Kind is not ("in" or "up") && !s.Name.StartsWith("dut.") && !s.Name.StartsWith("t.") && !s.Name.StartsWith("$root"))];
        if (items.Any(i => i.Count > 0 && i[0].Contains("t0)"))) { decl.Add("logic t0 = 0;"); items.Add([four ? "always_ff @(posedge clk) t0 <= 1;" : "initial #1 t0 = 1;"]); }
        if (bus is not null && inside.Count > 0) { decl.Insert(0, $"i_{name} {bus}();"); modules.Add([$"interface i_{name};", .. inside.In(), "endinterface"]); }
        // The same calls with constant arguments are worked out at build time.
        foreach (var (f, _) in pure)
        {
            var n = New("K"); List<(string V, string Is)> vs = [];
            foreach (var x in f.Args) { var v = New("kv"); var w = Init(x); vs.Add((v, w)); consts.Add($"{x.Decl()} {v} = {w};"); }
            consts.Add($"localparam {f.Ret!.Decl()} {n} = {f.Name}({Join(vs.Select(v => v.Is))});");
            if (!four) consts.Add($"initial #1 if ({n} !== {f.Name}({Join(vs.Select(v => v.V))})) $display(\"CONST %m.{n}\");");
        }
        static bool Routine(List<string> i) => i[0].StartsWith("function") || i[0].StartsWith("task");
        List<List<string>> first = [.. items.Where(Routine), consts], rest = [.. items.Where(i => !Routine(i))];
        r.Shuffle(rest);
        List<string> text = [$"module {name} #({Join(ports)}) (input logic clk, input logic rst_n, input logic clk2,"];
        if (port)
        {
            m.Port = $"p_{name}";
            foreach (var s in ins) s.Name = s.Name[2..];
            List<string> q = [.. ins.Concat(outs).Select(s => $"  {s.Decl()};")]; var mp = P(0.6);
            if (mp) q.Add("  modport mp(" + Join([.. ins.Select(s => $"input {s.Name}"), .. outs.Select(s => $"output {s.Name}")]) + ");");
            // Widths that follow W need the parameter there too.
            modules.Add([$"interface p_{name} #(parameter int W = {W});", .. q, "endinterface"]);
            text.Add($"  p_{name}{(mp ? ".mp" : "")} p);");
        }
        else { text.Add("  " + Join(ins.Select(s => $"input {s.Decl()}")) + ","); text.Add("  " + Join(outs.Select(s => $"output {s.Decl()}")) + ");"); }
        text.AddRange(decl.In()); text.AddRange(first.Concat(rest).SelectMany(i => i).In()); text.Add("endmodule");
        modules.Add(text); return m;
    }

    Sig Latch(List<Sig> sigs, List<(Sig S, char Dom)> regs, List<string> decl, List<List<string>> items)
    {
        var name = New("l"); var s = new Sig(name, NewType(), Edges.N | Edges.n); var c = new Ctx(sigs); var q = r.Fraction();
        var alone = four || plain || P(0.6);   // nothing else may write what an always_latch writes
        if (alone) decl.Add($"{s.Decl()} = {Init(s.T)};");
        else { decl.Add($"{s.Decl()};"); items.Add([$"initial {name} = {Init(s.T)};"]); }   // the latch stores again after this
        if (!four && P(0.25))   // open only until the nonblocking stores of the start
        {
            var once = New("en"); decl.Add($"logic {once} = 1;"); items.Add([$"initial {once} <= 0;"]);
            items.Add([$"{(alone ? "always_latch" : "always @*")} if ({once}) {name} {Pick("=", "<=")} {Init(s.T)};"]); s.Src = Edges.None; return s;
        }
        var head = Pick(alone ? "always_latch" : "always @*", !four && !plain ? "always @*" : "always_latch");
        if (q < 0.4) items.Add([$"{head} if (!clk) {name} = {Value(s.T, 3, c)};"]);
        else if (q < 0.7) { items.Add([$"{head} if (clk) {name} = {Value(s.T, 3, c)};"]); s.Src = Edges.P | Edges.p; }
        else
        {
            var en = New("en"); decl.Add($"logic {en} = 0;"); items.Add([$"always_ff @({(four || plain ? "posedge" : "negedge")} clk) {en} <= {Bit(2, c)};"]);
            var stable = sigs.Where(x => x.Src.Within(Edges.P)).ToList();
            c = new Ctx(stable.Count > 0 ? stable : regs.Where(x => x.Dom == 'P' && x.S.T is Vec).Select(x => x.S));
            items.Add([$"{head} if ({en}) {name} = {Value(s.T, 2, c)};"]); s.Src = Edges.P | Edges.N | Edges.AtOnce;
        }
        return s;
    }

    void Registers(Mod m, List<(Sig S, char Dom)> regs, Dictionary<string, string> start, List<Sig> sigs, List<Sig> ties, HashSet<char> doms, List<string> decl, List<List<string>> items)
    {
        const Edges divided = Edges.N | Edges.D | Edges.n;
        var ck = m.Clocks; List<(Sig S, char Dom)> left = [.. regs]; r.Shuffle(left);
        foreach (var make in ck.Make) make(new Ctx(sigs.Where(x => (x.Src & Edges.AtOnce) == 0)), new Ctx(sigs.Where(x => x.Src.Within(divided))));
        if (doms.Contains('G'))
        {
            decl.Add("logic gen_l = 0;"); decl.Add("wire gclk;");
            var c = new Ctx(sigs); items.Add([$"always_latch if (!clk) gen_l {(!four && P(0.3) ? "<=" : "=")} {Bit(2, c)};"]); items.Add(["assign gclk = clk & gen_l;"]);
        }
        while (left.Count > 0)
        {
            var (s, dom) = left[^1]; left.RemoveAt(left.Count - 1); List<Sig> grp = [s];
            foreach (var o in left.ToList()) if (o.Dom == dom && P(0.35)) { grp.Add(o.S); left.Remove(o); }
            // A latch that opens at the same edge changes in a race with the register.
            var not = dom switch { 'P' or 'G' => Edges.p, 'N' => Edges.n, _ => Edges.None };
            var ok = sigs.Where(x => dom == 'D' ? x.Src.Within(divided) : (x.Src & not) == 0).ToList();
            var c = new Ctx(ok.Count > 0 ? ok : grp, [.. m.Funcs.Where(f => f.Reads.All(ok.Contains))]);
            var edge = dom switch { 'P' => "posedge clk", 'N' => four ? "posedge clk" : "negedge clk", 'D' => "posedge dclk", 'G' => "posedge gclk", _ => edge2 };
            if (!four && dom != 'Q')
            {
                var falling = dom == 'N' || dom == 'D' && P(0.3); var clocks = dom switch { 'D' => ck.D, 'G' => ck.G, _ => ck.P };
                edge = $"{(falling ? "negedge" : "posedge")} {r.One(clocks.Count > 0 ? clocks : ["gclk"])}";
            }
            var kw = Pick("always_ff", "always_ff", "always");
            List<string> rst = [.. grp.Select(x => $"{x.Name} <= {delay}{(rst0 ? start[x.Name] : Init(x.T))};")];
            var reset = On("async", 0.7) && dom != 'D';
            if (grp.Count == 1 && !reset && s.T is Several { N: <= 40 } or St && grp.Count == 1 && !reset && On("pieces", 0.5))   // each block writes its own piece. A block for each of 256 elements, in nine instances, gave 13 MB of C++
            {
                List<(string Name, Ty Type)> ps = s.T is Several a ? [.. Enumerable.Range(0, a.N).Select(i => ($"{s.Name}[{a.At(i)}]", a.E))] : [.. ((St)s.T).Fields.Select(f => ($"{s.Name}.{f.Name}", f.Type))];
                if (s.T is Several t && P(0.5))
                {
                    var v = New("g"); var c2 = c.With(loops: [(v, t.N)]);
                    if (dom is 'P' or 'N' or 'G' && ck.All.Count > 0 && P(0.7)) { var (cv, n) = r.One(ck.All); edge = $"{edge.Split(' ')[0]} {cv}[{v} % {n}]"; }   // each element has its own clock
                    items.Add([$"for (genvar {v} = 0; {v} < {t.N}; {v}++) begin : {New("gb")}", $"  {kw} @({edge})", $"    if ({Bit(2, c2)}) {s.Name}[{t.At(v)}] <= {delay}{Value(t.E, 3, c2)};", "end"]);
                }
                else foreach (var (n, x) in ps) items.Add([$"{kw} @({edge}) begin", .. Statements([new Sig(n, x)], "<=", c, 1).In(), "end"]);
                continue;
            }
            List<string> body = [];
            if (delay != "")   // Verilator mixes up the order of delayed stores to one signal
                foreach (var x in grp)
                    if (P(0.5)) body.AddRange(Assign([x], "<=", c));
                    else { body.Add($"if ({Bit(2, c)}) begin"); body.AddRange(Assign([x], "<=", c).In()); body.Add("end"); }
            else { var depth = Between(1, 3); body = Statements(grp, "<=", c, depth, Between(1, 4)); }
            if (ties.Count > 0 && P(0.4)) body = [$"if ({Bit(1, new Ctx(ties))}) begin", .. body.In(), "end"];   // perhaps it never runs
            if (On("hoist", 0.4)) { var f = New("do"); items.Add([$"task automatic {f}();", .. body.In(), "endtask"]); body = [$"{f}();"]; }   // a task that writes the registers of the module
            if (reset)
            {
                var sync = P(0.3); var (how, active) = four ? ("", "!rst_n") : ResetOf(m, decl, items);
                items.Add([$"{kw} @({edge}{(sync || four ? "" : " or " + how)}) begin", $"  if ({active}) begin", .. rst.In(4), "  end else begin", .. body.In(4), "  end", "end"]);
            }
            else items.Add([$"{kw} @({edge}) begin", .. body.In(), "end"]);
        }
    }

    /// <summary>Adds an instance of ch and returns the signals that it makes.</summary>
    List<Sig> Instance(Mod ch, List<Sig> sigs, List<string> decl, List<List<string>> items, Mod m, HashSet<char> doms)
    {
        var u = New("u"); List<string> ps = []; List<Sig> made = [];
        // A module with processes that wait gets nothing that such a process writes, because it may read that at the same time.
        var c = new Ctx(sigs.Where(s => (s.Src & (Edges.AtOnce | (ch.Late ? Edges.T : 0))) == 0));
        var src = Edges.P | Edges.N | (ch.Latch ? Edges.AtOnce : 0) | (ch.Late ? Edges.T : 0);
        m.Latch |= ch.Latch; m.Late |= ch.Late;
        if (P(0.4) && ch.Port is null) ps.Add($".W({ch.W + Between(0, 9)})");
        if (ch.Params.Count > 0 && P(0.6)) ps.Add($".P0({Const(ch.Params[0].W)})");
        if (ch.Masks.Count > 0 && P(0.6)) ps.Add($".M0({Mask(ch.Masks[0].W)})");
        // An inverted clock behind a gated or inverted one may count an edge at time 0. The standard leaves that open.
        var ck = m.Clocks; var slow = false; var clk = doms.Contains('G') && !ch.Inverts && P(0.4) ? r.One(ck.G) : ch.Inverts ? "clk" : r.One(ck.P);
        if (On("derived", 0.5) && delay == "")
        {
            if (doms.Contains('D') && !ch.Latch && !ch.Up && P(0.5))   // it changes with registers on dclk
            {
                clk = r.One(ck.D); slow = true; src = src & ~Edges.P | Edges.D; c = new Ctx(sigs.Where(s => s.Src.Within(Edges.N | Edges.D | Edges.n)));
            }
            else if (!ch.Inverts && !ch.Low)
            {
                clk = "nclk"; m.Inverts = true;
                if (!m.Inverted) { m.Inverted = true; decl.Add("logic nclk = 1;"); items.Add(["always @(clk) nclk = ~clk;"]); }
            }
        }
        m.Up |= ch.Up; m.Inverts |= ch.Inverts; m.Low |= ch.Low;
        string Tie(string x, string v = "1'b0") => On("tied", 0.25) ? v : x;
        // A clock that never ticks, but not where an inverted copy of it would start with an edge.
        List<string> con = [$".clk({(ch.Inverts ? clk : Tie(clk))})", m.Reset && !slow && P(0.5) ? ".rst_n(rs)" : $".rst_n({Tie("rst_n", Pick("1'b1", "1'b0"))})", $".clk2({Tie("clk2")})"];
        if (ch.Port is not null)
        {
            var b = New("b"); decl.Add($"{ch.Port} {b}();"); con.Add($".p({b})");
            foreach (var s in ch.Ins) items.Add([$"assign {b}.{s.Name} = {Actual(s.T, c)};"]);
            made.AddRange(ch.Outs.Select(s => new Sig($"{b}.{s.Name}", s.T, src)));
        }
        static bool Flat(Sig s) => s.T.Packed() && s.T is not En && !s.T.Param();
        if (ch.Port is null && ps.Count == 0 && On("instarr", 0.7) && ch.Ins.Concat(ch.Outs).All(Flat) && ch.Ins.Concat(ch.Outs).Sum(s => s.T.W) < 400)
        {
            var k = Between(2, 4);
            foreach (var s in ch.Ins) { var e = Expr(2, c).E; con.Add($".{s.Name}({s.T.W * (P(0.3) ? 1 : k)}'({e}))"); }
            foreach (var s in ch.Outs) { var n = new Sig(New("q"), new Vec(s.T.W * k), src); decl.Add(n.Decl() + ";"); made.Add(n); con.Add($".{s.Name}({n.Name})"); }
            items.Add([$"{ch.Name} {u} {Pick($"[{k}]", $"[{k - 1}:0]", $"[0:{k - 1}]", $"[{k + 2}:3]")} ({Join(con)});"]);
            return made;
        }
        if (ch.Port is null)
        {
            foreach (var s in ch.Ins)
                if (s.T is Ua a && On("bounds", 0.6))   // elements pair up from left to right, whatever their numbers are
                {
                    var name = New("q"); var n = new Sig(name, Rebound(a), src); decl.Add(n.Decl() + ";"); items.Add([$"assign {name} = {Value(n.T, 2, c)};"]); con.Add($".{s.Name}({name})");
                }
                else con.Add($".{s.Name}({Actual(s.T, c)})");
            foreach (var s in ch.Outs)
            {
                var t = s.T;
                if (t.Number() && P(0.25)) { t = NewVec(); if (t is En) t = new Vec(t.W, t.Signed); }   // another width or sign
                if (t is Ua a && On("bounds", 0.6)) t = Rebound(a);
                if (t.Number() && !t.Param() && t.W > 1 && On("joined", 0.4))   // two wires, or a part of one
                {
                    if (P(0.5))
                    {
                        var k = Between(1, t.W - 1); Sig hi = new(New("q"), new Vec(t.W - k), src), lo = new(New("q"), new Vec(k), src);
                        foreach (var n in (Sig[])[hi, lo]) { decl.Add(n.Decl() + ";"); made.Add(n); }
                        con.Add($".{s.Name}({{{hi.Name}, {lo.Name}}})");
                    }
                    else
                    {
                        int a0 = Between(0, 9), b0 = Between(1, 9); var name = New("q"); var q = (Vec)Range(new Vec(t.W + a0 + b0)); var n = new Sig(name, q, src); decl.Add(n.Decl() + ";"); made.Add(n);
                        items.Add([$"assign {name}{q.Part(q.W - 1, a0 + t.W)} = {Expr(2, c).E};"]);
                        if (a0 > 0) items.Add([$"assign {name}{q.Part(a0 - 1, 0)} = {Expr(2, c).E};"]);
                        con.Add($".{s.Name}({name}{q.Part(a0 + t.W - 1, a0)})");
                    }
                    continue;
                }
                var o = new Sig(New("q"), t, src); decl.Add(o.Decl() + ";"); made.Add(o); con.Add($".{s.Name}({o.Name})");
            }
        }
        if (On("hier", 0.7))   // signals and functions inside the instance
        {
            var way = m.Name == "dut" ? Pick("", "", "dut.", "t.dut.", "$root.t.dut.") : ""; var inner = ch.Inner.Where(s => !s.T.Param()).ToList();
            foreach (var s in r.Some(inner, Math.Min(inner.Count, Between(1, 3)))) made.Add(new Sig($"{way}{u}.{s.Name}", s.T, src));
            var fs = ch.Own.Where(f => f.Reads.Count == 0).ToList();
            if (fs.Count > 0 && P(0.5)) { var f = r.One(fs); m.Funcs.Add(f with { Name = $"{way}{u}.{f.Name}" }); }
        }
        if (!four) items.AddRange(TiedWrites(u + ".", ch));
        r.Shuffle(con);
        items.Add([$"{ch.Name}{(ps.Count > 0 ? $" #({Join(ps)})" : "")} {u} (", .. con[..^1].Select(x => $"  {x},"), $"  {con[^1]});"]);
        return made;
    }
}
