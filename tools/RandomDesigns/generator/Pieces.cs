namespace RandomDesigns;

/// <summary>Signals that never change or only once, loops that aren't any, and registers with several writers.</summary>
public sealed partial class Gen
{
    static string Plus(int off) => off != 0 ? $" + {off}" : "";

    /// <summary>Signals that keep one value unless another module writes them.</summary>
    List<Sig> Tied(List<string> decl, List<List<string>> items)
    {
        List<Sig> made = [];
        for (var left = Between(1, 5); left > 0; left--)
        {
            Ty t = P(0.3) ? new Vec(1) : four || P(0.6) ? PackedType() : NewType(true); var s = new Sig(New("k"), t, kind: "tie"); var v = Init(t); made.Add(s);
            var k = Pick("never", "never", "wire", "itself", "same", "off"); s.Free = k == "never";
            if (k == "wire") { decl.Add($"{s.Decl()};"); items.Add([Pick($"assign {s.Name} = {v};", $"always_comb {s.Name} = {v};")]); continue; }
            if (Unset(t)) { decl.Add($"{s.Decl()};"); v = Zero(t); } else decl.Add($"{s.Decl()} = {v};");
            if (k == "itself") items.Add([$"always_ff @(posedge clk) {s.Name} <= {s.Name};"]);
            else if (k == "same") items.Add([four ? $"always_ff @(posedge clk) {s.Name} <= {v};" : $"always_ff @(posedge clk or negedge rst_n) if (!rst_n) {s.Name} <= {v}; else {s.Name} <= {Pick(v, s.Name)};"]);
            else if (k == "off")
            {
                var e = New("k"); decl.Add($"logic {e}{(four ? " = 0" : Pick("", " = 0"))};"); made.Add(new Sig(e, new Vec(1), kind: "tie") { Free = true });
                items.Add([$"always_ff @(posedge clk) if ({e}) {s.Name} <= {Init(t)};"]);
            }
        }
        return made;
    }

    /// <summary>Whether to declare a register without a start value. Two-state models start it with 0.</summary>
    bool Unset(Ty t) => (t is Ua u ? u.E : t).Number() && !four && On("tied", 0.8);

    static string Zero(Ty t) => t is Ua u ? u.E.HoldsEnum() ? "'{" + Join(Enumerable.Repeat(Zero(u.E), u.N)) + "}" : "'{default:'0}" : t is En e ? $"{e.Word}'({e.W}'d0)" : "'0";

    /// <summary>An input of an instance: a constant, a value with some constant bits, or any value.</summary>
    string Actual(Ty t, Ctx c)
    {
        if (On("tied", 0.35)) return Init(t);
        var v = Value(t, 2, c);
        if (!On("tied", 0.2) || !t.Number() || t.Param() || t.W < 2) return v;
        var n = Between(1, t.W - 1); var q = r.Fraction();
        return q < 0.4 ? $"{{{n}'({v}), {Const(t.W - n)}}}" : q < 0.8 ? $"{{{Const(t.W - n)}, {n}'({v})}}" : $"({v}) & {Const(t.W)}";
    }

    /// <summary>Places of n that together are all of it. Whole: bits of the place can be selected.</summary>
    List<(string Name, Ty Type, bool Whole)> Pieces(string n, Ty t, double deep = 0.3)
    {
        List<(string Name, Ty Type, bool Whole)> o;
        if (t is Several s) o = [.. Enumerable.Range(0, s.N).Select(i => ($"{n}[{s.At(i)}]", s.E, true))];
        else if (t is St or Us) o = [.. ((Fielded)t).Fields.Select(f => ($"{n}.{f.Name}", f.Type, true))];
        else if (t.Bits())
        {
            var v = (Vec)t; var cuts = r.Some([.. Enumerable.Range(1, v.W - 1)], Math.Min(v.W - 1, Between(1, 5))); cuts.Sort();
            o = [.. new[] { 0 }.Concat(cuts).Zip(cuts.Append(v.W)).Select(x => x.Second - x.First == 1 ? ($"{n}[{v.At(x.First)}]", (Ty)new Vec(1), false) : (n + v.Part(x.Second - 1, x.First), new Vec(x.Second - x.First), false))];
        }
        else return [(n, t, true)];
        return [.. o.SelectMany(x => x.Whole && o.Count < 9 && P(deep) ? Pieces(x.Name, x.Type, 0) : [x])];
    }

    /// <summary>A type with a few pieces.</summary>
    Ty Container()
    {
        while (true) { var t = NewType(); if (Pieces("x", t, 0).Count is >= 2 and <= 40) return t; }
    }

    /// <summary>Another signal that always equals x, by a way that hides which bits belong together.</summary>
    Sig Copy(Sig x, List<string> decl, List<List<string>> items)
    {
        var t = x.T; var y = new Sig(New("y"), t, x.Src); decl.Add($"{y.Decl()};"); string n = x.Name, m = y.Name, z = New("y"), i = New("i"); var w = t.W;
        string[] kinds = ["plain", "loop", .. t.Packed() ? new[] { "invert", "pack", "swap", "module", "function", "choose", "bits" } : []];
        switch (r.One(kinds))
        {
            case "loop" when t is Several s:
                var q = i + Plus(s.Off);
                if (P(0.5)) items.Add([$"always_comb for (int {i} = 0; {i} < {s.N}; {i}++) {m}[{q}] = {n}[{q}];"]);
                else items.Add([$"for (genvar {i} = 0; {i} < {s.N}; {i}++) begin : {New("gb")}", $"  assign {m}[{q}] = {n}[{q}];", "end"]);
                break;
            case "invert": decl.Add($"logic [{w - 1}:0] {z};"); items.Add([$"assign {z} = ~{n};"]); items.Add([$"assign {m} = ~{z};"]); break;
            case "pack":
                int a = Between(1, 40), b = Between(0, 9); decl.Add($"logic [{w + a + b - 1}:0] {z};");
                items.Add([$"assign {z} = {{{Const(a)}, {n}{(b > 0 ? ", " + Const(b) : "")}}};"]); items.Add([$"assign {m} = {z}[{b} +: {w}];"]); break;
            case "swap": decl.Add($"logic [{w - 1}:0] {z};"); items.Add([$"assign {z} = {{<<{{{n}}}}};"]); items.Add([$"assign {m} = {{<<{{{z}}}}};"]); break;
            case "module": Relay(); items.Add([$"relay #({w}) {New("u")}(.i({n}), .o({m}));"]); break;
            case "function":
                items.Add([$"function automatic logic [{w - 1}:0] {z}(input logic [{w - 1}:0] a);", $"  for (int i = 0; i < {w}; i++) {z}[i] = a[{w - 1} - i];", "endfunction"]); items.Add([$"assign {m} = {{<<{{{z}({n})}}}};"]); break;
            case "choose": items.Add([$"assign {m} = clk2 ? {n} : {n};"]); break;
            case "bits":
                decl.Add($"logic [{w - 1}:0] {z}, {z}_;"); items.Add([$"assign {z} = {n};"]); items.Add([$"always_comb for (int {i} = 0; {i} < {w}; {i}++) {z}_[{i}] = {z}[{i}];"]); items.Add([$"assign {m} = {z}_;"]); break;
            default: items.Add([$"assign {m} = {n};"]); break;
        }
        return y;
    }

    void Relay()
    {
        if (!modules.Any(x => x[0].StartsWith("module relay"))) modules.Insert(0, ["module relay #(parameter int N = 1) (input logic [N-1:0] i, output logic [N-1:0] o);", "  assign o = i;", "endmodule"]);
    }

    /// <summary>A signal whose pieces follow from each other, although no bit follows from itself.</summary>
    List<Sig> Knot(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        if (P(0.2)) return Ring(sigs, decl, items);
        var t = Container(); var x = new Sig(New("x"), t); decl.Add($"{x.Decl()};"); var ps = Pieces("", t); r.Shuffle(ps);
        var copies = Times(Between(0, 3), () => Copy(x, decl, items)); List<Sig> done = []; var src = Edges.None; List<string> block = []; var some = r.Some(sigs, Math.Min(sigs.Count, 5));
        void Close() { items.Add(["always_comb begin", .. block.In(), "end"]); block = []; }
        foreach (var (q, pt, whole) in ps)
        {
            var before = r.Some(done, Math.Min(done.Count, 5)); var c = new Ctx([.. some, .. before, .. before]); var v = Value(pt, Pick(1, 2, 2, 3), c); src |= c.Sources();
            // One block may write several pieces if it reads them only through a copy.
            if (copies.Count > 0 && !v.Contains(x.Name + ".") && !v.Contains(x.Name + "[") && P(0.5)) block.Add($"{x.Name}{q} = {v};");
            else items.Add([$"assign {x.Name}{q} = {v};"]);
            if (block.Count > 0 && P(0.3)) Close();
            var y = r.One([.. copies, x]);
            if (whole) done.Add(new Sig(y.Name + q, pt, src));
            else { var z = new Sig(New("y"), pt, src); decl.Add($"{z.Decl()};"); items.Add([$"assign {z.Name} = {y.Name}{q};"]); done.Add(z); }
        }
        if (block.Count > 0) Close();
        List<Sig> made = [x, .. copies];
        foreach (var y in made) y.Src = src;
        if (!t.Packed()) made.Add(Folded(x, decl, items));
        return made;
    }

    /// <summary>A ring that is open at one place, which changes.</summary>
    List<Sig> Ring(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var n = Between(2, 12); string e = New("y"), go = New("y"), a = New("y"); var c = new Ctx(sigs); var t = Pick<Ty>(new Vec(n), new Ua(n, new Vec(Pick(1, 5, 33))), new Pk(n, 4));
        var w = t is Several several ? several.E.W : 1; var s = new Sig(New("x"), t);
        decl.AddRange([$"logic [{n - 1}:0] {e}, {go};", $"logic [{w - 1}:0] {a};", $"{s.Decl()};"]);
        items.Add([$"assign {e} = {n}'(1) << ({Expr(2, c).E} % {n});"]); items.Add([$"assign {go} = {Value(new Vec(n), 2, c)};"]); items.Add([$"assign {a} = {Value(new Vec(w), 2, c)};"]);
        s.Src = c.Sources(); var y = P(0.6) ? Copy(s, decl, items) : s; var i = New("i"); var j = $"({i} + 1) % {n}"; var v = $"{e}[{i}] ? {a} : {go}[{i}] ? {y.Name}[{i}] : '0";
        if (y != s && P(0.4)) items.Add([$"always_comb for (int {i} = 0; {i} < {n}; {i}++) {s.Name}[{j}] = {v};"]);
        else items.Add([$"for (genvar {i} = 0; {i} < {n}; {i}++) begin : {New("gb")}", $"  assign {s.Name}[{j}] = {v};", "end"]);
        return y != s ? [s, y] : [s];
    }

    /// <summary>All pieces of x in one word.</summary>
    Sig Folded(Sig x, List<string> decl, List<List<string>> items)
    {
        var z = new Sig(New("y"), new Vec(32), x.Src); var all = string.Join(" ^ ", Pieces(x.Name, x.T, 0).Where(p => p.Type.Packed()).Select(p => $"32'({p.Name})"));
        decl.Add($"{z.Decl()};"); items.Add([$"assign {z.Name} = {(all == "" ? "0" : all)};"]); return z;
    }

    /// <summary>A register that several processes write: each its own pieces, at different edges, or in turns.</summary>
    List<Sig> Writers(List<Sig> sigs, List<string> decl, List<List<string>> items, bool latchOk)
    {
        Ctx At(string d) => new(sigs.Where(x => (x.Src & (d == "P" ? Edges.p : d == "N" ? Edges.n : 0)) == 0)); string Edge(string d) => d == "P" ? "posedge clk" : d == "N" ? four ? "posedge clk" : "negedge clk" : edge2;   // from x to 0 at the start is a falling edge in a four-state model
        string[] kinds = ["pieces", "pieces", four ? "turns" : "edges", "turns", .. latchOk ? new[] { "latch" } : []]; var k = r.One(kinds);
        if (k == "latch")
        {
            var lt = NewType(); var l = new Sig(New("l"), lt, Edges.N | Edges.n); decl.Add($"{l.Decl()} = {Init(lt)};");
            items.Add([$"{Pick("always_latch", "always @*")} if (!clk) {l.Name} <= {Value(lt, 2, new Ctx(sigs))};"]); return [l];
        }
        if (k is "edges" or "turns")
        {
            var wt = NewType(); var w = new Sig(New("w"), wt, k == "edges" ? Edges.P | Edges.N : Edges.P); decl.Add($"{w.Decl()} = {Init(wt)};"); var e = Bit(2, At("P"));
            (string D, string When)[] two = [("P", e), k == "edges" ? ("N", Bit(2, At("N"))) : ("P", $"!({e})")];
            foreach (var (d, q) in two) items.Add([$"always @({Edge(d)}) if ({q}) begin", .. Statements([w], "<=", At(d), 1).In(), "end"]);
            return [w];
        }
        var t = Container(); var s = new Sig(New("w"), t); var src = Edges.None; var ps = Pieces(s.Name, t); var blocks = new OrderedDictionary<(string, int), List<string>>();
        decl.Add($"{s.Decl()}{(four ? $" = {Init(t)}" : "")};");   // a four-state register that nothing sets stays x
        foreach (var (q, pt, _) in ps)
        {
            string[] ways = ["P", "P", "N", .. four ? [] : new[] { "logic" }, .. use2 ? new[] { "Q" } : [], .. latchOk ? new[] { "low", "high" } : []]; var d = r.One(ways);
            if (d is "P" or "N" or "Q")
            {
                var at = At(d); var l = $"{(P(0.5) ? $"if ({Bit(1, at)}) " : "")}{q} <= {Value(pt, 2, at)};"; src |= Enum.Parse<Edges>(d); var key = (d, r.Below(3));
                if (!blocks.TryGetValue(key, out var b)) blocks[key] = b = [];
                b.Add(l); continue;
            }
            var c = new Ctx(sigs); var v = Value(pt, 2, c);
            if (d == "logic") { items.Add([$"assign {q} = {v};"]); src |= c.Sources(); }
            else { items.Add([$"always_latch if ({(d == "low" ? "!" : "")}clk) {q} {Pick("=", "<=")} {v};"]); src |= d == "low" ? Edges.N | Edges.n : Edges.P | Edges.p; }
        }
        foreach (var ((d, _), b) in blocks) items.Add([$"always_ff @({Edge(d)}) begin", .. b.In(), "end"]);
        s.Src = src;
        return t.Packed() ? [s] : [s, Folded(s, decl, items)];
    }

    /// <summary>Over 32 KB of registers. A commit in VeloSim then copies only the blocks that differ.</summary>
    Sig Many(List<Sig> sigs, List<string> decl, List<List<string>> items, bool latchOk)
    {
        string[] gate = latchOk ? ["  logic l, e;", $"  if (N % 7 == 3) begin always_latch if (!clk) l <= d[N % 64] ^ d[(N * 5) % 64]; always_comb e {Pick("=", "<=")} l; assign ck = clk && e; end", "  else assign ck = clk;"] : ["  assign ck = clk;"];
        modules.Add(["module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);", "  logic [4095:0] wide = 0; logic ck; logic [63:0] a = 0, b = 0, c = 0, e_ = 0; logic [2:0] f = 0;", .. gate,
            "  always_ff @(posedge ck) begin a <= a + d; b <= a ^ {b[62:0], b[63]}; end", "  always_ff @(posedge clk) begin f[0] <= d[N % 64]; if (d[5:0] == 6'(N)) begin e_ <= d; wide <= {wide[4031:0], d}; end end",
            "  always_ff @(posedge clk) begin f[1] <= f[0] ^ d[1]; if (d[N % 60 +: 3] == 0) c <= c ^ d; end", "  always_ff @(negedge clk) f[2] <= f[1];",
            "  assign q = a ^ {b[31:0], b[63:32]} ^ c ^ e_ ^ wide[4095:4032] ^ wide[127:64] ^ 64'(f);", "endmodule"]);
        var s = new Sig(New("m"), new Vec(64), Edges.P | Edges.N); var d = New("m"); var n = Pick(66, 70, 90); var c = new Ctx(sigs.Where(x => (x.Src & Edges.AtOnce) == 0));
        decl.Add($"logic [63:0] {d}, {d}q [{n}];"); decl.Add($"{s.Decl()};");
        items.Add([$"assign {d} = {Value(new Vec(64), 1, c)} ^ {{57'h0, t.cyc[6:0]}};"]);
        items.Add([$"for (genvar i = 0; i < {n}; i++) begin : {New("gb")}", $"  bank #(i) u(.clk, .d({d} * 64'(2 * i + 1)), .q({d}q[i]));", "end"]);
        items.Add(["always_comb begin", $"  {s.Name} = 0;", $"  foreach ({d}q[i]) {s.Name} = {{{s.Name}[62:0], {s.Name}[63]}} ^ {d}q[i];", "end"]);
        return s;
    }

    /// <summary>Parts of the variable n that one statement can write, with their types.</summary>
    List<(string Name, Ty Type)> Places(string n, Ty t)
    {
        List<(string, Ty)> o = [(n, t)];
        if (t is Several s) { var i = r.Below(s.N); o.AddRange(Places($"{n}[{s.At(i)}]", s.E)); }
        else if (t is St or Us) { var (f, x) = r.One(((Fielded)t).Fields); o.AddRange(Places($"{n}.{f}", x)); }
        else if (t.Bits()) { var v = (Vec)t; var lo = r.Below(v.W); var hi = lo + r.Below(v.W - lo); o.Add(($"{n}[{v.At(lo)}]", new Vec(1))); o.Add((n + v.Part(hi, lo), new Vec(hi - lo + 1))); }
        return o;
    }

    /// <summary>Parts of the variable n that don't overlap, so that several blocks can write them at the same time.</summary>
    List<(string Name, Ty Type)> Split(string n, Ty t)
    {
        List<(string Name, Ty Type)> o;
        if (t is Several s) o = [.. Enumerable.Range(0, s.N).Select(i => ($"{n}[{s.At(i)}]", s.E))];
        else if (t is St f) o = [.. f.Fields.Select(x => ($"{n}.{x.Name}", x.Type))];
        else if (t.Bits()) { var v = (Vec)t; var c = 1 + r.Below(v.W - 1); o = [(n + v.Part(v.W - 1, c), new Vec(v.W - c)), (n + v.Part(c - 1, 0), new Vec(c))]; }
        else return [(n, t)];
        return [.. o.SelectMany(x => o.Count < 9 && P(0.3) && t is not Vec ? Split(x.Name, x.Type) : [x])];   // a part of a part is illegal
    }

    /// <summary>Initial blocks that never wait. They write signals that nothing else writes at time 0, some of them one signal in parts.</summary>
    List<List<string>> Starts(string path, Mod ch)
    {
        var blocks = Times(Between(1, 6), () => new List<string>());
        foreach (var s in ch.Ties)
        {
            if (!s.Free) continue;
            var skip = path != "" && !s.T.Packed() && P(0.3);
            if ((s.Started ?? skip) || s.T.Param() || !P(0.6)) continue;
            if (path == "") s.Started = true;
            var n = path + s.Name; var k = r.Fraction();
            if (s.T is Ua u && k < 0.3) { var v = New("i"); r.One(blocks).AddRange([$"for (int {v} = 0; {v} < {u.N}; {v}++)", $"  {n}[{v}{Plus(u.Off)}] = {Init(u.E)};"]); }
            else if (k < 0.75) { foreach (var (q, t) in Split(n, s.T)) if (P(0.8)) r.One(blocks).Add($"{q} {Pick("=", "=", "=", "<=")} {Init(t)};"); }
            else   // what the block has written itself can be read again
            {
                List<string> lines = [$"{n} = {Init(s.T)};"];
                foreach (var (q, t) in Places(n, s.T)[1..]) lines.Add(t.Number() ? $"{q} = {q} {Pick("+", "^")} {Const(t.W)};" : $"{q} = {Init(t)};");
                r.One(blocks).AddRange(lines);
            }
        }
        return [.. blocks.Where(b => b.Count > 0).Select(b => (List<string>)["initial begin", .. b.In(), "end"])];
    }

    /// <summary>
    /// Initial blocks that write signals that nothing else writes. With a path they are outside of the module ch.
    /// They write at times when nothing else happens: clocks have a period of 10 or 13, and one of the test benches
    /// prints at 8 and 13 of 13. Blocks inside and outside use different times, and so do two blocks for one signal.
    /// </summary>
    List<List<string>> TiedWrites(string path, Mod ch)
    {
        List<List<string>> o = []; List<List<(int At, List<string> Lines)>> blocks = [];
        foreach (var s in ch.Ties)
        {
            if (!s.Free || !P(0.45) || s.T.Param()) continue;
            var free = new List<int>();
            for (var x = path != "" ? 4 : 14; x < 500; x += 20) if (x % 13 is 1 or 3 or 4 or 12) free.Add(x);
            var at = r.Some(free, Pick(1, 2, 2, 3, 4)); var n = path + s.Name;
            if (path != "" && s.T.Packed() && (ch.Name == "dut" || knownFaults) && P(0.2))   // Verilator 5.050 sometimes forces the signal in other instances of the module too
            {
                at.Sort(); List<(int, List<string>)> force = [(at[0], [$"force {n} = {Init(s.T)};"])];
                if (at.Count > 1) force.Add((at[1], [$"release {n};"]));
                blocks.Add(force); continue;
            }
            List<(int At, List<string> Lines)> writes = [];
            foreach (var x in at)
            {
                List<string> lines = [];
                for (var left = Pick(1, 1, 2, 3); left > 0; left--)
                {
                    var (q, t) = r.One(Places(n, s.T)); var k = r.Fraction();
                    if (s.T is Ua u && k < 0.25) { var v = New("i"); lines.AddRange([$"for (int {v} = 0; {v} < {u.N}; {v}++){(P(0.4) ? $" if ({v} & 1)" : "")}", $"  {n}[{v}{Plus(u.Off)}] = {Init(u.E)};"]); }
                    else if (t.Number() && k < 0.45) lines.Add($"{q} = {q} {Pick("+", "^", "-")} {Const(t.W)};");
                    else lines.Add($"{q} {(at.Count == 1 && P(0.3) ? "<=" : "=")} {Init(t)};");
                }
                if (lines.Any(l => l.Contains("<=") && !l.Contains("for")))
                {
                    lines = [.. lines.Where(l => !l.Contains("for") && !l.StartsWith("  ")).Select(l => l.IndexOf(" = ", StringComparison.Ordinal) is >= 0 and var i ? l[..i] + " <= " + l[(i + 3)..] : l)];
                    if (lines.Count == 0) lines = [$"{n} = {Init(s.T)};"];
                }
                writes.Add((x, lines));
            }
            var first = P(0.5) ? Between(1, writes.Count) : writes.Count;   // one block, or two that write the same signal
            foreach (var b in (List<(int At, List<string> Lines)>[])[writes[..first], writes[first..]]) if (b.Count > 0) blocks.Add([.. b.OrderBy(w => w.At)]);
        }
        while (blocks.Count > 1 && P(0.4))   // one block that writes several signals
        {
            var (a, b) = (blocks[^1], blocks[^2]); blocks.RemoveRange(blocks.Count - 2, 2); blocks.Insert(0, [.. a.Concat(b).OrderBy(w => w.At)]);
        }
        foreach (var b in blocks)
        {
            List<string> lines = ["initial begin"]; var now = 0;
            foreach (var (x, w) in b) { if (x != now) lines.Add($"  #{x - now};"); lines.AddRange(w.In()); now = x; }
            lines.Add("end"); o.Add(lines);
        }
        if (P(0.8)) o.AddRange(Starts(path, ch));
        return o;
    }

    /// <summary>The same array type with other bounds.</summary>
    Ua Rebound(Ua t) { var x = new Ua(t.N, t.E) { Off = Pick(0, 1, 2, 5) }; x.Asc = P(0.5); x.Short = P(0.5); return x; }
}
