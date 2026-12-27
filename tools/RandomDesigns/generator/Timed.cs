namespace RandomDesigns;

/// <summary>Tasks that wait, clocking blocks, indexes that lie outside of what they index, and generate constructs that constants decide.</summary>
public sealed partial class Gen
{
    /// <summary>Ways to wait, and what must not be read afterwards because it may change at that moment. Nothing changes 3 time units after an edge.</summary>
    (string Wait, Edges Not) Moment(string? cb = null, bool late = true)
    {
        var k = Pick("p", "n", "s", "s", late ? "T" : "s", cb is null ? "p" : "c");
        return k switch
        {
            "p" => ("@(posedge clk);", Edges.p), "n" => ("@(negedge clk);", Edges.n), "T" => ("@(posedge clk); #4;", Edges.T | Edges.Q),
            // Code that waits for a clocking block goes on in the same time step after the registers got their new values, or before.
            "c" => ($"@({cb});", Edges.P | Edges.p | Edges.D | Edges.Q | Edges.AtOnce), _ => (late ? Pick("@(posedge clk); #3;", "@(negedge clk); #3;", "repeat (2) @(posedge clk); #3;") : "@(negedge clk); #3;", Edges.Q),
        };
    }

    static List<Sig> Settled(List<Sig> sigs, Edges not) => [.. sigs.Where(s => (s.Src & not) == 0)];

    /// <summary>
    /// Tasks that wait between reading their arguments and writing their results, in branches of a fork as well. One or two
    /// processes call them, at the same time too. What a branch reads is written by nobody else.
    /// </summary>
    List<Sig> Waiting(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        List<Sig> made = []; List<(string Name, List<Ty> In, Ty Out, Ty Io)> tasks = []; var fixedTask = P(0.2);
        for (int k = 0, n = Between(1, 2); k < n; k++)
        {
            string f = New("wt"), v = New("v"), w = New("v"); List<Ty> ins = Times(Between(1, 3), () => NewType()); Ty ot = NewType(), io = PackedType(), vt = NewType(), wt = PackedType();
            List<(string, Ty)> args = [.. ins.Select((t, i) => ($"a{i}", t))];
            Ctx At(Edges not, params (string, Ty)[] more) => new(Settled(sigs, not), locals: [.. args, .. more]);
            List<string> body = [$"z = {Init(ot)};"];
            for (var left = Between(1, 3); left > 0; left--)
            {
                var (wait, not) = Moment(); var form = Pick("line", "line", "fork", "none", "call", "repeat");
                List<string> Branch(string name, Ty t) { var (when, off) = Moment(); return ["begin", $"  {when}", .. Statements([new Sig(name, t)], "=", At(off, (name, t)), 2).In(), "end"]; }
                if (form == "call" && tasks.Count == 0) form = "line";
                body.AddRange(form switch
                {
                    "fork" => ["fork", .. Branch(v, vt).In(), .. Branch("z", ot).In(), .. P(0.5) ? Branch("y", io).In() : [], "join"],
                    "none" => ["fork", .. Branch(v, vt).In(), .. Branch(w, wt).In(), "join_none", "wait fork;"],
                    "call" => [wait, $"{tasks[0].Name}({Join([.. tasks[0].In.Select(t => Value(t, 1, At(not, (v, vt), (w, wt)))), $"tr{k}", $"tq{k}"])});"],
                    "repeat" => [$"repeat ({Between(2, 3)}) begin", $"  {wait}", .. Statements([new Sig(w, wt), new Sig("y", io)], "=", At(not, (v, vt), (w, wt), ("y", io)), 2).In(), "end"],
                    _ => [wait, .. Statements([new Sig(v, vt), new Sig(w, wt)], "=", At(not, (v, vt), (w, wt), ("y", io), ("z", ot)), 2)],
                });
            }
            List<(string, Ty)> all = [(v, vt), (w, wt), ("y", io)]; var settled = new Ctx([], locals: [.. args, .. all]);
            body.AddRange([$"y = {Value(io, 2, settled)};", $"z = {Value(ot, 2, settled)};"]);
            if (tasks.Count > 0) { all.Add(($"tr{k}", tasks[0].Out)); all.Add(($"tq{k}", tasks[0].Io)); }
            string Keep(Sig s, Ty t) => $"  {(fixedTask ? "static " : P(0.3) ? "automatic " : "")}{s.Decl()} = {Init(t)};";
            items.Add([$"task {(fixedTask ? "static" : "automatic")} {f}({Join([.. args.Select(a => $"input {new Sig(a.Item1, a.Item2).Decl()}"), $"output {new Sig("z", ot).Decl()}", $"inout {io.Decl()} y"])});",
                Keep(new Sig(v, vt), vt), Keep(new Sig(w, wt), wt), .. tasks.Count == 0 ? [] : new[] { Keep(new Sig($"tr{k}", tasks[0].Out), tasks[0].Out), Keep(new Sig($"tq{k}", tasks[0].Io), tasks[0].Io) }, .. body.In(), "endtask"]);
            tasks.Add((f, ins, ot, io));
        }
        for (var left = fixedTask ? 1 : Between(1, 2); left > 0; left--)
        {
            var (f, ins, ot, io) = r.One(tasks); if (fixedTask) f = tasks[^1].Name; if (fixedTask) (f, ins, ot, io) = tasks[^1];
            // A block that starts the task at an edge looks for its edge again only when the task has ended.
            if (P(0.35))
            {
                var counter = new Sig(New("r"), INT, Edges.P | Edges.N | Edges.T); string o = New("v"), q = New("v"), g = New("pr"); var up = P(0.7); decl.Add($"{counter.Decl()} = 0;"); made.Add(counter);
                decl.AddRange([$"{new Sig(o, ot).Decl()} = {Init(ot)};", $"{io.Decl()} {q} = {Init(io)};"]);
                var at = new Ctx(Settled(sigs, up ? Edges.p : Edges.n), locals: [(q, io)]);
                // Not `=`: the task may end at an edge where others read the counter.
                items.Add([$"always @({(up ? "posedge" : "negedge")} clk) begin : {g}", $"  {f}({Join(ins.Select(t => Value(t, 2, at)))}, {o}, {q});", $"  {counter.Name} <= {counter.Name} + 1;", "end"]);
                continue;
            }
            string z = New("v"), y = New("v"); List<(string, Ty)> own = [(z, ot), (y, io)]; var (wait, not) = Moment(); var direct = P(0.25); var last = P(0.7) ? Edges.P : Edges.N; var c = new Ctx(Settled(sigs, not), locals: own);
            var s = new Sig(New("r"), direct ? ot : NewType(), direct ? Edges.T : last); decl.Add($"{s.Decl()} = {Init(s.T)};"); made.Add(s); string call = $"{f}({Join(ins.Select(t => Value(t, 2, c)))}, ";
            var edge = last == Edges.P ? "@(posedge clk);" : "@(negedge clk);"; var late = new Ctx(Settled(sigs, last == Edges.P ? Edges.p : Edges.n), locals: own);
            // The last wait of the task isn't known here, so the results go to a variable first.
            items.Add([$"initial begin : {New("pr")}", $"  static {new Sig(z, ot).Decl()} = {Init(ot)};", $"  static {io.Decl()} {y} = {Init(io)};", $"  {Pick("forever", "while (1)", $"repeat ({Between(5, 30)})")} begin", $"    {wait}", $"    {call}{z}, {y});",
                // Verilator 5.050 loses a nonblocking store of a whole array variable in a block that waits.
                .. direct ? new[] { "    @(posedge clk); #4;", $"    {s.Name} {(s.T.Packed() || knownFaults ? Pick("=", "<=") : "=")} {z};" } : [$"    {edge}", .. Statements([s], "<=", late, 2).In(4)], "  end", "end"]);
        }
        return [.. made, .. made.Where(s => !s.T.Packed()).ToList().Select(s => Folded(s, decl, items))];
    }

    /// <summary>A clocking block. One process drives its outputs at any time, also through functions and tasks, and reads its inputs.</summary>
    List<Sig> Drives(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        List<Sig> made = [], outs = [], ins = []; string cb = New("cb"), f = New("dv"), g = New("dt"); var c = new Ctx(sigs.Where(s => (s.Src & Edges.AtOnce) == 0)); List<string> lines = [];
        for (var left = Between(0, 2); left > 0; left--)
        {
            var x = new Sig(New("x"), PackedType()); decl.Add($"{x.Decl()};"); items.Add([$"assign {x.Name} = {Value(x.T, 2, c)};"]);
            lines.Add($"  input {Pick("", "#1step ", "#2 ")}{x.Name};"); ins.Add(new Sig($"{cb}.{x.Name}", x.T));
        }
        for (var left = Between(1, 2); left > 0; left--)
        {
            var (skew, src) = Pick(("", Edges.P), ("#0 ", Edges.P), ("#4 ", Edges.T)); var o = new Sig(New("r"), PackedType(), src); decl.Add($"{o.Decl()} = {Init(o.T)};"); made.Add(o);
            lines.Add($"  output {skew}{o.Name};"); outs.Add(new Sig($"{cb}.{o.Name}", o.T));
        }
        // Drives some cycles ahead have an output of their own: which of two drives that meet counts isn't clear from the standard.
        Sig? ahead = outs.Count > 1 ? outs[0] : null; if (ahead is not null) outs.RemoveAt(0);
        var main = !decl.Any(d => d.StartsWith("default clocking")) && P(0.5);
        decl.AddRange([$"{(main ? "default " : "")}clocking {cb} @(posedge clk);", .. lines, "endclocking"]);
        // Verilator 5.050 loses drives made after the clock edge until an output with a skew has changed.
        var calm = knownFaults || !lines.Any(l => l.Contains("#4"));
        List<Ty> args = Times(Between(1, 2), () => PackedType()); List<(string, Ty)> named = [.. args.Select((t, i) => ($"a{i}", t))]; var inputs = Join(named.Select(a => $"input {a.Item2.Decl()} {a.Item1}"));
        items.Add([$"function automatic void {f}({inputs});", .. Statements([r.One(outs)], "<=", new Ctx([], locals: named), 2).In(), "endfunction"]);
        var (inner, _) = Moment(cb, calm); items.Add([$"task automatic {g}({inputs});", $"  {inner}", .. Statements([r.One(outs)], "<=", new Ctx([], locals: named), 2).In(), "endtask"]);
        // Verilator 5.050 forgets the value of such a drive when the next one comes before it is done.
        string[] Ahead(string value) { var n = Between(1, 3); return [$"{ahead!.Name} <= ##{n} ({value});", .. knownFaults ? new string[0] : [$"repeat ({n + 1}) @(posedge clk);"]]; }
        // What the inputs were at the last edge can be read when the edge is over.
        List<(string, Ty)> seen = [.. ins.Select(i => (i.Name, i.T))]; List<string> body = [];
        for (var left = Between(1, 4); left > 0; left--)
        {
            var (wait, not) = Moment(cb, calm); var at = new Ctx(Settled(sigs, not), locals: not is Edges.p ? null : seen); if (main && not.HasFlag(Edges.P) && P(0.5)) wait = $"##{Between(1, 3)};";
            body.Add(wait); var o = r.One(outs);
            body.AddRange(Pick("line", "line", "function", "task", "cycles") switch
            {
                "function" => [$"{f}({Join(args.Select(t => Value(t, 2, at)))});"], "task" => [$"{g}({Join(args.Select(t => Value(t, 2, at)))});"],
                "cycles" when main && ahead is not null => Ahead(Value(ahead.T, 2, at)), _ => Statements([o], "<=", at, 2),
            });
        }
        if (ins.Count > 0) { var s = new Sig(New("r"), PackedType(), Edges.N); decl.Add($"{s.Decl()} = {Init(s.T)};"); made.Add(s); items.Add([$"always @(negedge clk) {s.Name} <= {Value(s.T, 2, new Ctx([], locals: seen))};"]); }
        items.Add([$"initial begin : {New("pr")}", "  @(posedge clk);", "  forever begin", .. body.In(4), "  end", "end"]);
        return made;
    }

    /// <summary>
    /// Registers written and read with indexes that can be negative, far too large or wider than 64 bits. A write outside
    /// does nothing. A read outside gives 0, because what is read there has only two states. Verilator 5.050 takes only 32 bits of an index.
    /// </summary>
    List<Sig> Far(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = Early(sigs); List<Sig> made = []; List<string> body = []; string a = New("m"), v = New("r"), i = New("i"), j = New("i"), k = New("i"); int n = Pick(2, 3, 5, 8, 10, 16), w = Pick(1, 7, 8, 31, 33, 64, 65, 100), low = knownFaults ? Pick(0, 0, 1, 5) : 0, size = Pick(8, 13, 32, 40, 64, 70, 128, 150), wide = Pick(65, 70, 96, 128, 130);
        Ty et = BITS(w), vt = BITS(size); var up = P(0.3); decl.Add($"{et.Decl()} {a} {(up ? $"[{low}:{low + n - 1}]" : $"[{low + n - 1}:{low}]")} = '{{default:{Init(et)}}};"); decl.Add($"{vt.Decl()} {v} = {Init(vt)};");
        body.AddRange([$"automatic logic [{wide - 1}:0] {i} = {Value(new Vec(wide), 2, c)};", $"automatic logic signed [{Pick(5, 8, 12)}:0] {j} = {Pick("", "-")}{Cast(new Vec(8), Expr(2, c).E)};", $"automatic longint {k} = 64'({Value(new Vec(8), 1, c)}) << {Pick(0, 1, 30, 32, 56)};"]);
        // An index that differs from one inside only in a high bit shows where the high bits get lost.
        string At(int most) => !knownFaults ? Pick(j, $"{i}[7:0]", $"{i}[20:3]", $"({j} - {Between(1, 9)})", $"int'({k}[7:0]) + {Between(0, most)}") : Pick(i, j, k, $"{i}[7:0]", $"({i} % {most + 3})", $"(({i} % {most}) | ({wide}'(1) << {Pick(8, 16, 31, 32, 63, 64)}))", $"({j} - {Between(1, 9)})", $"{low + most}", $"-{Between(1, 3)}", $"({k} + {Between(0, most)})");
        string Row() => $"{a}[{At(n)}]"; string Bits(string of, int width) => $"{of}[{At(width)}{Pick("", $" +: {Between(1, Math.Min(width, 40))}", $" -: {Between(1, Math.Min(width, 40))}")}]";
        for (var left = Between(2, 6); left > 0; left--)
        {
            var target = Pick(Row(), w > 1 ? Bits(Row(), w) : Row(), Bits(v, size), Bits(v, size));
            body.Add($"{(P(0.4) ? $"if ({Bit(2, c)}) " : "")}{target} <= {Value(new Vec(Pick(w, 8, 40)), 2, c)};");
        }
        for (var left = Between(1, 3); left > 0; left--)
        {
            var s = new Sig(New("r"), NewVec() is En ? new Vec(8) : new Vec(Pick(1, 8, 32, 65)), Edges.P); decl.Add($"{s.Decl()} = {Init(s.T)};"); made.Add(s);
            body.Add($"{s.Name} <= {Pick(Row(), w > 1 ? Bits(Row(), w) : Row(), Bits(v, size))};");
        }
        items.Add([$"{Pick("always", "always_ff")} @(posedge clk) begin", .. body.In(), "end"]);
        made.Add(new Sig(v, vt, Edges.P)); var sum = new Sig(New("y"), new Vec(Math.Max(w, 32)), Edges.P); decl.Add($"{sum.Decl()};"); made.Add(sum);
        var x = New("i"); items.Add(["always_comb begin", $"  {sum.Name} = 0;", $"  for (int {x} = {low}; {x} < {low + n}; {x}++) {sum.Name} = ({sum.Name} << 1) ^ {a}[{x}];", "end"]);
        return made;
    }

    /// <summary>Generate constructs that compare constants of any width and sign, and loops with bounds of any type.</summary>
    List<Sig> Decided(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var c = new Ctx(sigs); List<(string, Ty)> known = []; List<Sig> made = [];
        for (var left = Between(1, 3); left > 0; left--) { var t = new Vec(Width(), P(0.6)); var x = New("C"); decl.Add($"localparam {t.Decl()} {x} = {Const(t.W, t.Signed)};"); known.Add((x, t)); }
        Ctx K() => new([], locals: known); string Truth() => P(0.3) ? Bit(3, K()) : $"{Expr(2, K()).E} {Pick("<", ">", "<=", ">=", "==", "!=")} {Expr(2, K()).E}";
        var t0 = NewType(); var y = New("y"); string To() => $"assign {y} = {Value(t0, 2, c)};"; List<string> body;
        if (P(0.3)) { var on = new Vec(Pick(4, 8, 33, 65), P(0.5)); var e = Value(on, 2, K());
            // Verilator 5.050 refuses 'inside' with ? there, and gets signed values of different sizes wrong.
            string Label() => knownFaults ? Value(on, 2, K()) : known[0].Item2 is Vec { Signed: true } ? Const(on.W) : Pick(Const(on.W), known[0].Item1);
            if (!knownFaults) { e = $"unsigned'({on.W}'({e}))"; on = new Vec(on.W); }
            body = [$"case ({e})", $"  {Label()}: {To()}", $"  {Const(on.W, on.Signed)}, {Label()}: begin : {New("gb")} {To()} end", $"  default: {To()}", "endcase"]; }
        else body = [$"if ({Truth()}) begin : {New("gb")}", $"  {To()}", $"end else if ({Truth()}) {To()}", $"else begin : {New("gb")}", $"  if ({Truth()}) {To()}", $"  else {To()}", "end"];
        items.Add(body); made.Add(new Sig(y, t0, c.Sources())); decl.Add($"{made[0].Decl()};");
        var n = Between(2, 9); var el = Element(); var z = new Sig(New("y"), new Ua(n, el), Edges.None); var g = New("g"); var cz = new Ctx(sigs); string Num(int v) => Pick($"{v}", $"5'd{v}", $"6'sd{v}", $"64'd{v}", $"70'd{v}", $"8'({v})", $"32'sh{v:x}");
        var head = Pick($"for (genvar {g} = {Num(0)}; {g} < {Num(n)}; {g}++)", $"for (genvar {g} = {n - 1}; {g} >= 0; {g}--)", $"for (genvar {g} = {Num(0)}; {g} != {Num(n)}; {g} = {g} + {Num(1)})", $"for (genvar {g} = {Num(0)}; {g} <= {Num(n - 1)}; {g} += {Num(1)})");
        var low = Value(el, 2, cz.With(loops: [(g, n)])); var high = Value(el, 2, cz.With(loops: [(g, n)]));
        items.Add([$"{head} begin : {New("gb")}", $"  if ({g} {Pick("<", ">", "==", "!=", ">=")} {Pick(Num(Between(0, n)), $"-4'sd{Between(1, 7)}", known[0].Item1)}) assign {z.Name}[{g}] = {low};", $"  else assign {z.Name}[{g}] = {high};", "end"]);
        z.Src = cz.Sources(); decl.Add($"{z.Decl()};"); made.Add(z);
        return [.. made, .. made.Where(s => !s.T.Packed()).ToList().Select(s => Folded(s, decl, items))];
    }
}
