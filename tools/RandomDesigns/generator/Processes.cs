namespace RandomDesigns;

/// <summary>Functions with text and containers, clocks and resets, processes that wait, assertions, reports, forces and C functions.</summary>
public sealed partial class Gen
{
    static bool Free(Sig x) => (x.Src & Edges.AtOnce) == 0;

    /// <summary>A function that writes its arguments as text and returns a number for it.</summary>
    (Fn, List<string>) TextFunction()
    {
        var name = New("tx"); List<Ty> args = []; List<string> format = [], values = [];
        for (int i = 0, k = Between(1, 3); i < k; i++)
        {
            var t = PackedType(); var n = $"a{i}"; args.Add(t); var q = r.Fraction();
            if (t is En && q < 0.4) { format.Add("%s"); n += ".name()"; }
            else if (q < 0.6 && !Zeroed(t)) format.Add(Pick("%0d", "%d", "%h", "%0h", "%b", "%0b", "%o", "%5d", "%08h", "%x"));
            else format.Add(P(0.4) ? Pick("%p", "%0p") : "%h");
            values.Add(n);
        }
        List<string> o = [$"function automatic int {name}({Inputs(Arguments(args))});", "  string s, u;", "  int h = 7;", $"  s = $sformatf(\"{string.Join(Pick(" ", ":", "<"), format)}\", {Join(values)});"];
        o.AddRange(Times(Between(1, 3), () => Pick("", "  s = s.toupper();", "  s = {s, \"-\", s};", "  s = {2{s}};", "  if (s.len() > 3) s = s.substr(1, s.len() - 2);", "  s.putc(0, \"z\");", "  u.itoa(s.len()); s = {u, s};",
            "  u = s; if (u == s) s = {u, \"!\"};", "  if (s < \"5\") s = {s, \"<\"};", "  h = s.atoi();", "  h = s.atohex();", "  case (s) \"0\", \"1\": h = 3; default: h = 9; endcase")));
        o.Add(Pick("  foreach (s[i]) h = h * 31 + s[i];", "  for (int i = 0; i < s.len(); i++) h = h * 31 + int'(s.getc(i));"));
        if (style["import"] > 0.5) o.Add("  h = h ^ c_text(s);");
        o.Add("  return h;"); o.Add("endfunction");
        return (new Fn(name, args, INT), [.. o.Where(l => l != "")]);
    }

    /// <summary>A function that fills a queue, a dynamic array or an associative array and reads it again.</summary>
    (Fn, List<string>) ContainerFunction()
    {
        Vec t = NewVec(), rt = NewVec(); var name = New("co"); string et = t.Decl(), rd = rt.Decl();
        List<string> o = [$"function automatic {rd} {name}(input {et} a0, input logic [7:0] a1, input {et} a2);"];
        var k = Pick("queue", "queue", "dynamic", "assoc", "text"); string Cast(string e) => rt.Word is null ? e : $"{rd}'({e})";
        string Put()
        {
            var e = Pick("a0", "a2", Expr(1, new Ctx([], locals: [("a0", t), ("a1", new Vec(8)), ("a2", t)])).E);
            return e is "a0" or "a2" ? e : $"{t.Word ?? t.W.ToString()}'({e})";   // Verilator 5.050 calculates what it adds to a queue with too few bits
        }
        if (k == "queue")
        {
            o.AddRange([$"  {et} q[$];", $"  {rd} z = {Init(rt)};", "  for (int i = 0; i < int'(a1[2:0]) + 1; i++) begin", $"    q.push_{Pick("back", "front")}({Put()});", $"    if (a1[i]) q.push_back({Put()});", "  end"]);
            o.AddRange(Times(Between(1, 4), () => Pick($"  void'(q.pop_{Pick("back", "front")}());", "  q.insert(1, a2);", "  q.delete(0);", "  if (q.size() > 2) q = q[1:$];", "  q = {q, a0};", "  q.reverse();", "  if (q.size() > 3) q = q[0:$-1];", $"  q[0] = {Put()};")));
            o.AddRange([$"  foreach (q[i]) z = {Cast("(z << 1) ^ q[i] ^ i")};", $"  z = {Cast("z ^ q.size()")};"]);
        }
        else if (k == "dynamic")
        {
            o.AddRange([$"  {et} d[];", $"  {rd} z = {Init(rt)};", "  d = new[int'(a1[3:0]) + 2];", $"  foreach (d[i]) d[i] = {Put()};", "  d[a1[3:0]] = a2;"]);
            if (P(0.5)) o.Add(P(0.5) ? "  d = new[d.size() + 3](d);" : "  d = new[2](d);");
            if (style["import"] > 0.5) o.AddRange(["  begin", $"    int e[5], o[{Pick("5", "2:6", "7:3")}];", "    foreach (e[i]) e[i] = i * 3 + int'(a1);", "    c_reverse(e, o);", $"    foreach (o[i]) z = {Cast("(z << 1) ^ o[i]")};", "  end"]);
            o.AddRange([$"  foreach (d[i]) z = {Cast("(z << 1) ^ d[i]")};", $"  z = {Cast("z ^ d.size()")};"]);
        }
        else
        {
            var key = k == "text" ? "string" : Pick("int", "logic [7:0]", "byte"); string K(string e) => k == "text" ? $"$sformatf(\"k%0d\", {e})" : e;
            o.AddRange([$"  {et} m[{key}];", $"  {key} k;", $"  {rd} z = {Init(rt)};", $"  for (int i = 0; i < 6; i++) m[{K("(i * 37 + a1) % 50")}] = {Put()};", $"  if (m.exists({K("a1 % 50")})) m.delete({K("a1 % 50")});", $"  m[{K("7")}] = a2;"]);
            if (P(0.5)) o.AddRange(["  if (m.first(k)) do", $"    z = {Cast("(z << 1) ^ m[k]")};", "  while (m.next(k));"]);
            else o.Add($"  foreach (m[i]) z = {Cast("(z << 1) ^ m[i]")};");
            o.Add($"  z = {Cast("z ^ m.num()")};");
        }
        o.Add("  return z;"); o.Add("endfunction");
        return (new Fn(name, [t, new Vec(8), t], rt), o);
    }

    /// <summary>The clocks are only logic of clk (and of div for D), so all registers on them read what was there before the edge.</summary>
    Clocks NewClocks(Mod m, HashSet<char> doms, List<string> decl, List<List<string>> items, bool latchOk)
    {
        var ck = new Clocks();
        if (doms.Contains('G')) ck.G.Add("gclk");
        if (doms.Contains('D')) ck.D.Add("dclk");
        if (four || !On("clocks", 0.8)) return ck;
        m.Low = true;   // must not get a clock that is 1 at time 0
        void ByRelay(int n, string a, string b) { Relay(); items.Add([$"relay #({n}) {New("u")}(.i({a}), .o({b}));"]); }
        string Same(string n)
        {
            var k = Pick("assign", "comb", "relay", "function", "and"); var w = New("ck"); decl.Add($"logic {w};");
            if (k == "relay") ByRelay(1, n, w);
            else if (k == "function") { var f = New("cf"); items.Add([$"function automatic logic {f}(input logic a); return a; endfunction"]); items.Add([$"assign {w} = {f}({n});"]); }
            else items.Add([k == "assign" ? $"assign {w} = {n};" : k == "comb" ? $"always_comb {w} = {n};" : $"assign {w} = {n} & 1'b1;"]);
            return w;
        }
        // A clock that ticks with n if a condition holds. The condition changes only while the output can't.
        string Gate(string n, bool divided, params string[] kinds)
        {
            var k = r.One(kinds); string w = New("ck"), e = New("e"); decl.Add($"logic {w}, {e} = 0;");
            if (k == "or") { items.Add([$"assign {w} = {n} | {e};"]); ck.Make.Add((a, b) => items.Add([$"always_latch if ({n}) {e} = {Bit(2, divided ? b : a)};"])); }
            else
            {
                items.Add([$"assign {w} = {Pick($"{n} & {e}", $"{n} && {e}", $"{e} ? {n} : 1'b0")};"]); var head = k == "latch" ? $"always_latch if (!{n})" : $"always_ff @(negedge {n})";
                ck.Make.Add((a, b) => items.Add([$"{head} {e} {(k == "latch" ? "=" : "<=")} {Bit(2, divided ? b : a)};"]));
            }
            return w;
        }
        for (var left = Between(1, 3); left > 0; left--) ck.P.Add(Same(r.One(ck.P)));
        if (doms.Contains('G'))
        {
            List<string> low = ["gclk"];   // they are 0 while clk is 0
            for (var left = Between(1, 3); left > 0; left--) low.Add(Gate(r.One([.. ck.P, .. low]), false, "latch", "falling"));
            if (P(0.4)) ck.G.Add(Gate(r.One(ck.P), false, "or"));
            if (P(0.5)) low.Add(Same(r.One(low)));
            // A selection that changes at the falling edge, when all of its clocks are 0.
            string Choice(int width) { var e = New("e"); decl.Add($"logic [{width - 1}:0] {e} = 0;"); ck.Make.Add((a, _) => items.Add([$"always_ff @(negedge clk) {e} <= {Value(new Vec(width), 2, a)};"])); return e; }
            if (P(0.5)) { var w = New("ck"); decl.Add($"logic {w};"); items.Add([$"assign {w} = {Choice(1)} ? {r.One(ck.P)} : {r.One(low)};"]); low.Add(w); }
            var n = Pick(2, 4, 4, 8); var all = New("cv"); var parts = Times(n, () => r.One([.. ck.P, .. low, .. low])); var k = r.Fraction(); var flat = $"logic [{n - 1}:0] {all}";
            if (k < 0.35) { decl.Add(flat + ";"); items.Add([$"assign {all} = {{{Join(parts)}}};"]); }
            else if (k < 0.7) { decl.Add(P(0.5) ? $"logic {all} [{n}];" : flat + ";"); items.AddRange(parts.Select((x, i) => new List<string> { $"assign {all}[{i}] = {x};" })); }
            else
            {
                string e = New("e"), i = New("i"); decl.Add($"{flat}, {e} = 0;"); ck.Make.Add((a, _) => items.Add([$"always_latch if (!clk) {e} = {Value(new Vec(n), 2, a)};"]));
                items.Add([P(0.6) ? $"always_comb for (int {i} = 0; {i} < {n}; {i}++) {all}[{i}] = clk & {e}[{i}];" : $"assign {all} = {{{n}{{clk}}}} & {e};"]);
            }
            if (P(0.4) && decl.Any(d => d.Contains(flat))) { var b = New("cv"); decl.Add($"logic [{n - 1}:0] {b};"); ByRelay(n, all, b); all = b; }
            ck.All.Add((all, n)); ck.G.AddRange(low[1..]); ck.G.AddRange(r.Some([.. Enumerable.Range(0, n)], 2).Select(i => $"{all}[{i}]"));
            if (P(0.4)) { var w = New("ck"); decl.Add($"logic {w};"); items.Add([$"assign {w} = {all}[{Choice(31 - int.LeadingZeroCount(n))}];"]); ck.G.Add(w); }
        }
        if (doms.Contains('D'))
        {
            var d = New("div"); decl.Add($"logic [2:0] {d} = 0;"); items.Add([$"always_ff @(posedge {r.One(ck.P)}) {d} <= {d} + 1;"]); ck.D.AddRange([$"{d}[0]", $"{d}[1]"]);
            if (P(0.6)) ck.D.Add(Gate($"{d}[0]", true, "latch", "falling"));
            if (P(0.4)) ck.D.Add(Same(r.One(ck.D)));
            ck.Data.Add(new Sig(d, new Vec(3), Edges.P));
        }
        if (latchOk)   // clocks as data. They change at once with the edge, so registers on that edge don't read them.
        {
            const Edges both = Edges.P | Edges.N | Edges.AtOnce; List<string> names = [.. ck.P, .. ck.G];
            ck.Data.AddRange(r.Some(names, Math.Min(3, names.Count)).Select(x => new Sig(x, new Vec(1), both, "clock"))); m.Latch = true;
            if (ck.All.Count > 0 && decl.Any(x => x.Contains($"logic [{ck.All[0].N - 1}:0] {ck.All[0].Name}"))) ck.Data.Add(new Sig(ck.All[0].Name, new Vec(ck.All[0].N), both, "clock"));
        }
        return ck;
    }

    /// <summary>The event and the condition of an asynchronous reset.</summary>
    (string How, string Active) ResetOf(Mod m, List<string> decl, List<List<string>> items)
    {
        if (!On("syncreset", 0.6)) return ("negedge rst_n", "!rst_n");
        if (!m.Reset)   // it starts with rst_n and ends at a clock edge
        {
            m.Reset = true; decl.AddRange([$"logic rs = {(rst0 ? 0 : 1)};", "wire arst;"]);
            items.Add(["always_ff @(posedge clk or negedge rst_n) if (!rst_n) rs <= 0; else rs <= 1;"]); items.Add(["assign arst = !(rst_n && rs);"]);
        }
        return Pick(("negedge rs", "!rs"), ("posedge arst", "arst"), ("posedge arst", "arst"));
    }

    /// <summary>Ends a run after the whole time step, because simulators may end in the middle of it. Four-state designs get their clock from outside.</summary>
    string End => four ? "$finish;" : "#1 $finish;";

    /// <summary>How a process waits, and the time at which it writes.</summary>
    (string, char, string?) ProcessKind()
    {
        var k = Pick("edges", "late", "argument", "fork", "any", "none", "event", "while", "mailbox", "wait", "clocked", "caller");
        if (k == "any") return P(0.5) ? (k, 'T', "disable fork;") : (k, 'N', "wait fork;");
        return (k, k is "edges" or "while" ? 'P' : k is "late" or "event" or "argument" or "clocked" ? 'T' : 'N', null);
    }

    /// <summary>Code that waits for edges, delays or other code and writes the packed signal s. All reads are of settled values.</summary>
    List<List<string>> Process(Sig s, List<Sig> sigs)
    {
        string At(Edges e, int n = 2, List<(string, Ty)>? more = null) => Value(s.T, n, new Ctx(sigs.Where(x => (x.Src & e) == 0), locals: more));
        string v = New("v"), w = New("v"), t = s.T.Decl(); List<string> loc = [$"  static {t} {v} = {Init(s.T)}, {w} = {Init(s.T)};"]; List<(string, Ty)> both = [(v, s.T), (w, s.T)];
        var (k, last, tail) = s.Wait; var loop = Pick("forever", $"repeat ({Between(5, 40)})", "while (1)"); var head = $"initial begin : {New("pr")}";
        switch (k)
        {
            case "edges":
                return [[head, .. loc, $"  {loop} begin", $"    @(posedge clk) {v} = {At(Edges.p)};", Pick("    @(negedge clk);", "    repeat (2) @(negedge clk);", "    @(posedge clk or negedge clk);"),
                    $"    {w} = {Value(s.T, 2, new Ctx(sigs.Where(Free), locals: [(v, s.T)]))};", "    @(posedge clk);", $"    {s.Name} <= {At(Edges.p, 2, both)};", "  end", "end"]];
            case "late": return [[Pick("always begin", "initial forever begin"), "  @(posedge clk);", "  #4;", $"  {s.Name} {Pick("=", "<=")} {At(Edges.T, 3)};", "end"]];
            case "argument":   // a task that waits after it was called and stores its argument then
                var f = New("tw");
                return [[$"task automatic {f}(input {t} a);", "  @(posedge clk);", "  #4;", $"  {s.Name} = a;", "endtask"], [head, .. loc, $"  {loop} begin", "    @(negedge clk);", $"    {f}({At(Edges.n)});", "  end", "end"]];
            case "clocked" or "caller":   // a clocked block that calls a task which waits longer than a cycle, so it misses the edges in between
                string g = New("tw"), kept = k == "clocked" ? s.Name : New("tv"); var held = P(0.5) ? $"repeat ({Between(1, 3)}) @(posedge clk);" : $"#{Between(1, 2)}4;"; /* #34 ends when a testbench with a period of 13 prints */ var call = $"{g}({At(Edges.p)});";
                List<string> own = [.. k == "clocked" ? new string[0] : [$"{t} {kept} = {Init(s.T)};"], $"task automatic {g}(input {t} a);", $"  {held}", .. held[0] == '#' ? new string[0] : ["  #4;"], $"  {kept} = a;", "endtask"];
                if (k == "clocked") return [own, [$"always @(posedge clk) {call}"]];
                own.AddRange(["always @(posedge clk) begin", $"  {call}", "  @(negedge clk);", $"  {s.Name} <= {(P(0.5) ? kept : Value(s.T, 2, new Ctx(sigs.Where(x => (x.Src & Edges.n) == 0), locals: [(kept, s.T)])))};", "end"]);
                return [own];
            case "wait":
                var q = sigs.Where(x => x.Kind == "reg" && x.Src == Edges.P && x.T is Vec).ToList(); List<string> hold = [];
                if (q.Count > 0) { var x = r.One(q); var xt = (Vec)x.T; hold = [$"    wait ({x.Name}{(xt.W > 1 && xt.Word is null ? $"[{xt.At(0)}]" : "")} {Pick("==", "!=")} 0);"]; }
                return [[head, .. loc, "  forever begin", "    @(posedge clk);", "    #4;", .. hold, "    @(negedge clk);", $"    {s.Name} <= {At(Edges.n, 3)};", "  end", "end"]];
            case "while":
                return [[head, .. loc, "  static int n = 0;", "  forever begin", "    n = 0;", $"    do begin @(posedge clk); n++; end while (n < {Between(2, 5)} && !({Bit(1, new Ctx(sigs.Where(x => (x.Src & Edges.p) == 0)))}));",
                    $"    {s.Name} <= {At(Edges.p, 2, [("n", INT)])};", "  end", "end"]];
            case "event" or "mailbox":
                // Verilator 5.050 misses some changes right after a get, so s gets the value at the next edge.
                var e = New("ev"); var ev = k == "event";
                var (first, send, get) = ev ? ($"event {e};", $"-> {e};", $"@({e}) {v} = {At(Edges.T)};") : ($"mailbox #({t}) {e} = new;", $"{e}.put({v});", $"{e}.get({v});");
                return [[first], [head, .. loc, "  forever begin", "    @(posedge clk);", "    #4;", $"    {v} = {At(Edges.T)};", $"    {send}", "  end", "end"],
                    [$"initial begin : {New("pr")}", .. loc, "  forever begin", $"    {get}", ev ? $"    {s.Name} = {v};" : $"    @(negedge clk) {s.Name} <= {v};", "  end", "end"]];
        }
        string a = $"begin #4; {v} = {At(Edges.T)}; end", b = $"begin @(negedge clk); {w} = {At(Edges.n)}; end";
        if (P(0.5)) (a, b) = (b, a);
        string[] end = k switch { "fork" => ["    join"], "any" => ["    join_any", $"    {tail}"], _ => ["    join_none", "    wait fork;"] };
        // After join_any the first branch has finished 4 time units after the edge, and nothing else happens then.
        return [[head, .. loc, $"  {loop} begin", "    @(posedge clk);", "    fork", $"      {a}", $"      {b}", .. end, $"    {s.Name} <= {At(last switch { 'P' => Edges.p, 'N' => Edges.n, _ => Edges.T }, 2, both)};", "  end", "end"]];
    }

    /// <summary>
    /// Clocked blocks that only print, as checkers do. Most are silent for many cycles, then print at each edge for a while.
    /// Every line starts with RP and the time, because blocks that run at the same edge may print in any order.
    /// </summary>
    void Reports(Clocks ck, List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        string n = New("rn"), h = New("rh"), o = New("ro"); var at = Pick(5, 9, 17); var q = NewVec(); var qd = q.Decl();
        decl.Add($"int {n} = 0, {o} = 0; {qd} {h} = {Init(q)};");
        var early = new Ctx(sigs.Where(x => (x.Src & Edges.p) == 0));
        items.Add(["always_ff @(posedge clk) begin", $"  {n} <= {n} + 1;", $"  if ({n} % {at} == 3) {h} <= {Value(q, 2, early)};", $"  if ({n} % {Between(2, 7)} == 0) {o} <= {o} + 1;", "end"]);
        for (var left = Between(2, 8); left > 0; left--)
        {
            var dom = r.One("PPPNG"); var k = New("rp"); var names = dom == 'G' ? ck.G : ck.P; var edge = $"{(dom == 'N' ? "negedge" : "posedge")} {r.One(names.Count > 0 ? names : ["clk"])}";
            Sig[] own = [new(h, q, Edges.P), new(n, INT, Edges.P)]; var c = new Ctx([.. sigs.Where(x => (x.Src & (dom == 'N' ? Edges.n : Edges.p)) == 0), .. own, .. own]); var low = Between(0, 45);
            var when = Pick($"{n} % 64 == {Between(1, 55)}", $"{n} > {low} && {n} < {low + Between(2, 15)}", q.W > 1 ? $"{h}[0]" : h, $"{h} == {h}_{k}", $"$time > {low * 10} && $time < {low * 10 + 95}", $"$time % 70 == {Pick(5, 8, 3)}", "");
            if (when.Contains("_rp")) { decl.Add($"{qd} {h}_{k} = {Init(q)};"); items.Add([$"always_ff @(posedge clk) if ({n} % 23 == 9) {h}_{k} <= {h};"]); }
            if (when == "" || P(0.4)) when = when != "" ? $"({when}) && {Bit(2, c)}" : $"{Bit(1, c)} && {Bit(1, c)}";

            // The format and the values of one line. V is a variable to show too.
            (string Format, string Values) Text(string? v = null)
            {
                List<string> vs = v is null ? [] : [v];
                vs.AddRange(Times(Between(0, 3), () => r.Below(5) switch { 0 => Value(NewVec(), 1, c), 1 => o, 2 => n, 3 => h, _ => Value(NewVec(), 2, c) }));
                vs = [.. vs.Select(x => Ask.IsName(x) ? x : x.Contains("{<<") ? n : $"{{{x}}}")];   // Verilator 5.050 prints too many bits of some signed values and casts
                var format = $"\"RP %0t {k}{Pick("", ":", " %%")}" + string.Concat(vs.Select(x => x == v ? " %0d" : Pick(" %0d", " %h", " %b", " %0h")));
                return (format, string.Concat(vs.Prepend("$time").Select(x => $", {x}")));
            }
            List<string> Tell(string? v = null)
            {
                var x = r.Fraction(); var (f, vs) = Text(v); var plainly = $"$display({f}\"{vs});";
                if (x < 0.6) return [plainly];
                if (x < 0.75) return [$"$write({f} \", {vs[2..]});", $"$display(\"%0d\", {o});"];
                if (x < 0.9) return [$"$fwrite({Pick("1", "32'h8000_0001")}, {f}\\n\"{vs});"];
                var (f2, vs2) = Text(); return [plainly, $"$display({f2}\"{vs2});"];
            }
            var kind = Pick("if", "if", "if", "else", "assert", "count", "last", "case", "loop", "reset"); var head = Pick("always_ff", "always", "always"); List<string> body;
            switch (kind)
            {
                case "if": body = [$"if ({when}) begin", .. Tell().In(), "end"]; break;
                case "else": body = [$"if ({when}) begin", .. Tell().In(), $"end else if ({n} == {Between(1, 55)}) begin", .. Tell().In(), "end"]; break;
                case "assert": body = [$"assert (!({when})) else begin", .. Tell().In(), "end"]; break;
                case "count":   // counts its own runs or reports
                    var cv = New("rv"); head = "always"; var every = P(0.5);
                    body = [$"static int {cv} = 0;", .. every ? new[] { $"{cv} = {cv} + 1;" } : [], $"if ({when}) begin", .. every ? [] : new[] { $"  {cv}++;" }, .. Tell(cv).In(), "end"]; break;
                case "last":   // compares with the edge before
                    var lv = New("rv"); head = "always"; var e = Value(q, 1, c);
                    body = [$"static {qd} {lv} = {Zero(q)};", $"automatic {qd} {lv}_ = {e};", $"if ({lv} != {lv}_ && ({when})) begin", .. Tell(lv).In(), "end", $"{lv} = {lv}_;"]; break;
                case "case":
                    body = [$"case ({n}[{Between(3, 4)} +: 2])"];
                    foreach (var i in r.Some([0, 1, 2, 3], 2)) { body.Add($"  {i}: if ({when}) begin"); body.AddRange(Tell().In(4)); body.Add("  end"); }
                    body.AddRange(["  default: ;", "endcase"]); break;
                case "loop": var iv = New("i"); body = [$"for (int {iv} = 0; {iv} < {Between(2, 4)}; {iv}++) if (({n} >> {iv}) % 32 == {Between(1, 30)}) begin", .. Tell(iv).In(), "end"]; break;
                default: body = [$"if (!rst_n) begin if ({n} > 0) $display(\"RP %0t {k} reset\", $time); end else if ({when}) begin", .. Tell().In(), "end"]; edge += Pick(" or negedge rst_n", ""); break;
            }
            items.Add([$"{head} @({edge}) begin", .. body.In(), "end"]);
        }
        if (P(0.15)) items.Add([$"always @(posedge clk) if ({n} == {Between(20, 58)} && {Bit(1, early)}) begin", $"  {Pick(End, End, "$warning(\"RP\");")}", "end"]);
    }

    /// <summary>A register whose fields have a clocked block each, with their own enables and resets. Some share a clock, some a block.</summary>
    Sig FieldsWithBlocks(Mod m, List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var n = Between(3, 7); var t = Pick<Ty>(new Pk(n, Width()), structs.Count > 0 ? new PkSt(n, r.One(structs)) : new Pk(n, 90), structs.Count > 0 ? r.One(structs) : new Pk(n, 33), new Ua(n, new Vec(Width())));
        var s = new Sig(New("f"), t); decl.Add($"{s.Decl()} = {Init(t)};"); var src = Edges.None; var ready = Bit(1, new Ctx(sigs.Where(Free))); var ps = Split(s.Name, t); r.Shuffle(ps);
        while (ps.Count > 0)
        {
            List<(string Name, Ty Type)> some = [];
            for (var left = Math.Min(ps.Count, Pick(1, 1, 1, 2)); left > 0; left--) { some.Add(ps[^1]); ps.RemoveAt(ps.Count - 1); }
            var rising = r.One("PPPPN") == 'P'; var d = rising ? Edges.P : Edges.N; src |= d;
            var c = new Ctx([.. sigs.Where(x => (x.Src & (rising ? Edges.p : Edges.n)) == 0), new Sig(s.Name, t, d)]);   // it may read the other fields
            List<string> body = [.. some.Select(x => $"{x.Name} <= {Value(x.Type, 2, c)};")], reset = [.. some.Select(x => $"{x.Name} <= {Init(x.Type)};")]; var k = r.Fraction();
            if (P(0.2))   // the block needs its process
            {
                var z = New("k"); decl.Add($"int {z} = 0;"); sigs.Add(new Sig(z, INT, d));
                body.Add(Pick($"{z} <= {z} + (process::self() != null ? 1 : 2);", $"{z} <= {z} + $urandom_range(3, 3);")); reset.Add($"{z} <= 0;");
            }
            var on = P(0.6) ? ready : Bit(1, c); var edge = rising ? "posedge clk" : "negedge clk"; var active = "!rst_n";
            if (k < 0.5) { (var how, active) = ResetOf(m, decl, items); edge += $" or {how}"; }
            List<string> head = k < 0.75 ? [$"if ({active}) begin", .. reset.In(), $"end else if ({on}) begin"] : [$"if ({on}) begin"];
            items.Add([$"always_ff @({edge}) begin", .. head.In(), .. body.In(4), "  end", "end"]);
        }
        s.Src = src;
        return t.Packed() ? s : Folded(s, decl, items);
    }

    /// <summary>Elements that come from different places, put into one variable, and readers that choose one of them by an index.</summary>
    List<Sig> Elements(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var n = Pick(2, 3, 4, 5, 5, 8, 9, 9, 16, 17); Ty et = structs.Count > 0 && P(0.7) ? r.One(structs) : NewVec(); List<Sig> made = [], each = []; var srcs = Edges.None;
        if (et is Vec v0 && (v0 is En || v0.Param || v0.Word is not null)) et = new Vec(v0.Param ? 40 : v0.W);
        var t = et is St st0 ? new PkSt(n, st0) : Pick<Ranged>(new Pk(n, et.W), new Vec(n * et.W), new Ua(n, new Vec(et.W))); var flat = t is Vec;
        for (var i = 0; i < n; i++)   // a register, or logic for the whole element or its fields
        {
            var e = new Sig(New("e"), et); var k = r.Fraction();
            if (k < 0.4)
            {
                var c = new Ctx(sigs.Where(x => (x.Src & Edges.p) == 0)); decl.Add($"{e.Decl()} = {Init(et)};"); e.Src = Edges.P;
                items.Add([$"always_ff @(posedge clk) if ({Bit(1, c)}) {e.Name} <= {Value(et, 2, c)};"]);
            }
            else
            {
                var c = new Ctx(sigs); decl.Add($"{e.Decl()};");
                foreach (var (q, pt) in k < 0.8 ? Split(e.Name, et) : [(e.Name, et)]) items.Add([$"assign {q} = {Value(pt, Pick(1, 1, 2), c)};"]);
                e.Src = c.Sources();
            }
            each.Add(e); srcs |= e.Src;
        }
        made.AddRange(r.Some(each, Math.Min(n, 2)));
        for (var left = Between(1, 3); left > 0; left--)   // the same elements, also in another order
        {
            var order = each.ToList();
            if (P(0.4)) order.Reverse();
            var b = new Sig(New("b"), t, srcs); decl.Add($"{b.Decl()};"); string At(string i) => flat ? $"{b.Name}[({i}) * {et.W}{Plus(t.Off)} +: {et.W}]" : $"{b.Name}[{t.At(i)}]";
            if (t is Ua || flat && t.Asc || P(0.4)) items.AddRange(order.Select((e, i) => new List<string> { $"assign {At(i.ToString())} = {e.Name};" }));
            else items.Add([$"assign {b.Name} = {{{Join((t.Asc ? order : Enumerable.Reverse(order)).Select(e => e.Name))}}};"]);
            if (t.Packed()) made.Add(b);
            for (var readers = Between(1, 3); readers > 0; readers--)
            {
                var clocked = P(0.3); var c = new Ctx(sigs.Where(x => !clocked || (x.Src & Edges.p) == 0)); var way = r.Fraction(); var i = Index(n, c);
                if (clocked && (srcs & Edges.p) != 0) continue;
                var ft = et; var f = "";
                if (et is St st && way < 0.6) { (var q, ft) = r.One(st.Fields); f = "." + q; }
                var y = new Sig(New("y"), ft); var v = At(i) + f; var bits = P(0.2) && ft.Number() ? $"{ft.W}'({v})" : v;
                if (clocked) { decl.Add($"{y.Decl()} = {Init(ft)};"); items.Add([$"always_ff @(posedge clk) if ({Bit(1, c)}) {y.Name} <= {bits};"]); y.Src = Edges.P; }
                else if (P(0.3) && ft.Number())   // no element for some numbers
                {
                    var j = New("i"); decl.Add($"{y.Decl()};"); items.Add(["always_comb begin", $"  automatic int {j} = {i};", $"  {y.Name} = {j} == {r.Below(n)} ? {Init(ft)} : {At(j)}{f};", "end"]);
                }
                else { decl.Add($"{y.Decl()};"); items.Add([$"assign {y.Name} = {bits};"]); }
                if (!clocked) y.Src = srcs | c.Sources();
                made.Add(y);
            }
        }
        return made;
    }

    /// <summary>Logic, nets and registers that clocked and waiting processes force to a constant or to another signal, and release.</summary>
    List<Sig> Forces(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        List<Sig> made = []; var k = New("fc"); decl.Add($"int {k} = 0;"); items.Add([$"always_ff @(posedge clk) {k} <= {k} + 1;"]);
        for (var left = Between(1, 4); left > 0; left--)
        {
            var dom = r.One("PPNT"); Ty t = P(0.7) ? NewVec() : structs.Count > 0 ? r.One(structs) : r.One([new Vec(40)]); var kind = Pick("wire", "logic", "reg", "clock");
            if (t is En || t.Param()) t = new Vec(t.Param() ? 8 : t.W);
            var s = new Sig(New("fo"), t); var c = new Ctx(sigs.Where(x => (x.Src & (Edges.AtOnce | Edges.T)) == 0)); var target = s.Name; var tt = t;
            var e = dom switch { 'P' => Edges.P | Edges.p, 'N' => Edges.N | Edges.n, _ => Edges.T };
            if (kind == "clock")   // the clock of a register is held
            {
                dom = 'N'; string ck = New("ck"), kn = New("fc"); target = ck; tt = new Vec(1); c = new Ctx([.. sigs.Where(x => x.Src.Within(Edges.N)), new Sig(kn, INT, Edges.N)]);
                decl.AddRange([$"int {kn} = 0;", $"wire {ck};", $"{s.Decl()} = {Init(t)};"]); items.Add([$"always_ff @(negedge clk) {kn} <= {k};"]);
                items.Add([$"assign {ck} = clk & {kn}[{Between(0, 2)}];"]); items.Add([$"always_ff @(posedge {ck}) {s.Name} <= {Value(t, 2, c)};"]); s.Src = Edges.P;
            }
            else if (kind == "reg") { decl.Add($"{s.Decl()} = {Init(t)};"); items.Add([$"always_ff @(posedge clk) if ({Bit(1, c)}) {s.Name} <= {Value(t, 2, c)};"]); s.Src = Edges.P | e; }
            else { decl.Add($"{(kind == "wire" && t.Word() is null ? "wire " : "")}{t.Decl()} {s.Name};"); items.Add([$"assign {s.Name} = {Value(t, 2, c)};"]); s.Src = c.Sources() | e; }
            var follow = kind != "clock" && knownFaults ? sigs.Where(x => x.Kind == "reg" && x.T == t && x.Src.Within(Edges.P | Edges.N)).ToList() : [];
            var at = r.Some([.. Enumerable.Range(3, 53)], Pick(1, 2, 2, 4)); at.Sort(); List<(int When, string Act)> acts = [];
            for (var j = 0; j < at.Count; j++)
                if (j % 2 == 0)
                {
                    acts.Add((at[j], $"force {target} = {(follow.Count > 0 ? r.One(follow).Name : kind == "clock" ? "0" : Init(tt))};"));
                    if (follow.Count > 0) s.Src |= Edges.P | Edges.N;
                }
                else if (P(0.85)) acts.Add((at[j], $"release {target};"));
            if (dom == 'T') items.Add(["initial begin", .. acts.Select(a => $"  wait ({k} == {a.When}); #4 {a.Act}"), "end"]);
            else items.Add([$"always @({(dom == 'P' ? "posedge" : "negedge")} clk) begin", .. acts.Select((a, j) => $"  {(j > 0 ? "else " : "")}if ({k} == {a.When}) {a.Act}"), "end"]);
            made.Add(s);
        }
        return made;
    }

    /// <summary>
    /// A clocked block that writes variables of the module through C functions and in the actions of assertions, and schedules
    /// stores to wide memories. Other logic reads all of them. Returns the variables.
    /// </summary>
    List<Sig> Calls(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        var rising = r.One("PPN") == 'P'; Edges later = rising ? Edges.P : Edges.N, now = later | (rising ? Edges.p : Edges.n);
        var c = new Ctx(sigs.Where(x => (x.Src & now & Edges.AtOnce) == 0)); List<Sig> made = []; List<string> o = [];
        Sig Var(Ty t, Edges src) { var s = new Sig(New("k"), t, src); decl.Add($"{s.Decl()} = {Init(t)};"); made.Add(s); return s; }
        // A variable of type t that changes at once, or an element of one.
        string Place(Ty t) { if (Held(t) != t || P(0.6)) return Var(t, now).Name; var n = Between(2, 9); var s = Var(new Ua(n, t), now); return $"{s.Name}[{Index(n, c)}]"; }
        for (var left = Between(1, 4); left > 0; left--)
        {
            var k = Pick("next", "not", "long", "mix", "turn", "swap", "reverse", "assert", "assert", "memory", "memory", "copy"); var own = c.With(sigs: [.. c.Sigs, .. made]); List<string> l;
            switch (k)
            {
                case "next": l = [$"c_next({Value(BITS(100), 2, own)}, {Place(BITS(100))});"]; break;
                case "not": l = [$"c_not({Value(BITS(40, "logic"), 2, own)}, {Place(BITS(40, "logic"))});"]; break;
                case "long": l = [$"{Place(LONG)} = c_long({Value(LONG, 2, own)}, {Value(INT, 1, own)});"]; break;
                case "mix": { var s = Var(INT, later); l = [$"{s.Name} <= c_mix({Value(INT, 2, own)}, {s.Name});"]; break; }
                case "turn": l = [$"c_turn({Place(INT)}, {Value(INT, 2, own)});"]; break;
                case "swap": { string a = Place(BITS(128)), b = Place(BITS(128)); var s = Var(INT, later); l = [$"{s.Name} <= c_swap({a}, {b});"]; break; }
                case "reverse":
                {
                    var n = Between(2, 6); string a = Var(new Ua(n, INT), now).Name, b = Var(new Ua(n, INT), now).Name;
                    l = [$"{a}[{Index(n, c)}] = {Value(INT, 2, own)};", $"c_reverse({a}, {b});"]; break;
                }
                case "assert":
                {
                    var t = NewVec(); var op = Pick("=", "<="); var s = Var(t, op == "=" ? now : later); string Store() => $"{s.Name} {op} {Value(t, 2, own)}";
                    l = [$"assert ({Bit(2, own)}) {Pick("", Store() + "; ")}else {Store()};"]; break;
                }
                case "memory":   // some words of an entry, and the old entry
                {
                    int n = Pick(4, 8, 32), w = Pick(3, 4, 5); Sig s = Var(new Ua(n, new Vec(32 * w)), later), q = Var(new Vec(32 * w), later); var i = New("i");
                    l = [P(0.6) ? $"for (int {i} = 0; {i} < {w}; {i}++) if ({Bit(1, own.With(loops: [(i, w)]))}) {s.Name}[{Index(n, own)}][{i}*32 +: 32] <= {Value(new Vec(32), 2, own)};" : $"{s.Name}[{Index(n, own)}] <= {Value(new Vec(32 * w), 2, own)};",
                        $"{q.Name} <= {s.Name}[{Index(n, own)}];"]; break;
                }
                default:   // an entry that changes at once
                {
                    int n = Pick(4, 8, 32), w = Pick(66, 96, 128, 160); var s = Var(new Ua(n, new Vec(w)), now); string a = Index(n, own), b = Index(n, own);
                    l = [$"{s.Name}[{a}] = {s.Name}[{b}] ^ {Value(new Vec(w), 2, own)};"]; break;
                }
            }
            if (P(0.6)) l = [$"if ({Bit(2, own)}) begin", .. l.In(), "end"];
            o.AddRange(l);
        }
        foreach (var x in made.Where(x => x.T is Ua).ToList())   // Verilator 5.050 forgets an array between edges if only this block uses it
        {
            var i = c.With(); i.Read = []; var t = (Ua)x.T; var at = Index(t.N, i); var y = new Sig(New("k"), t.E, x.Src | i.Sources()); decl.Add($"{y.Decl()};"); items.Add([$"assign {y.Name} = {x.Name}[{at}];"]); made.Add(y);
        }
        var edge = $"{(rising ? "posedge" : "negedge")} clk";
        if (P(0.35))   // the block needs its process
        {
            var s = Var(INT, later).Name;
            o.Add(Pick($"if (process::self() != null) {s} <= {s} + 1;", $"{s} <= {s} + $urandom_range(3, 3);", $"begin process me; me = process::self(); if (me.status() == process::RUNNING) {s} <= {s} + 5; end"));
        }
        if (P(0.25)) items.Add(["initial begin", "  forever begin", $"    @({edge});", .. o.In(4), "  end", "end"]);
        else items.Add([$"always @({edge}) begin", .. o.In(), "end"]);
        return made;
    }

    /// <summary>An assertion that counts in s how often it fails, or a cover statement that counts matches.</summary>
    List<List<string>> Assertion(Sig s, List<Sig> sigs, bool top)
    {
        var c = new Ctx(sigs.Where(x => (x.Src & Edges.p) == 0 && x != s)); string X(int d = 2) => Bit(d, c); var n = New("as"); string Count(string op, int by = 1) => $"{s.Name}_c {op} {s.Name}_c + {by};"; var q = r.Fraction();
        if (q < 0.3) return [["always_ff @(posedge clk) begin", $"  {n}: assert ({X()}) {(P(0.6) ? "" : Count("<=", 2))}else {Count("<=")}", "end"]];
        string V()
        {
            var x = Expr(1, c).E; var k = r.Fraction();
            if (k < 0.35) return $"({x} == $past({x}{Pick("", "", ", 2")}))";
            return k < 0.7 ? $"{Pick("$rose", "$fell", "$stable", "$changed")}({(P(0.5) ? X(1) : x)})" : X();
        }
        var ready = $"{s.Name}_n > 4";
        var body = Pick($"{ready} |-> {V()}", $"{ready} && {V()} |-> {V()}", $"{ready} && {V()} |=> {V()}", $"{ready} && {V()} |-> ##{Between(1, 3)} {V()}", $"{ready} && {V()} ##1 {V()} |-> {(knownFaults ? V() : $"({V()} != 0)")}", $"not ({ready} && {V()})");
        if (!body.Contains("|=>") && !body.Contains("##") && top && P(0.5)) body = $"disable iff (!rst_n) {body}";
        List<List<string>> o = [[$"always_ff @(posedge clk) if ({s.Name}_n < 9) {s.Name}_n <= {s.Name}_n + 1;"]];
        if (knownFaults && P(0.2)) o.Add([$"{n}: cover property (@(posedge clk) {ready} && {V()}) {Count("=")}"]);
        else if (P(0.3)) { o.Add([$"property {n}_p;", $"  @(posedge clk) {body};", "endproperty"]); o.Add([$"{n}: assert property ({n}_p) else {Count("=")}"]); }
        else o.Add([$"{n}: assert property (@(posedge clk) {body}) else {Count("=")}"]);
        return o;
    }
}
