namespace RandomDesigns;

/// <summary>
/// Processes with named events, edges of parts of a variable, assignments that wait between reading and writing, and blocks and
/// processes that are stopped from outside. Everything is read before an edge or 3 to 4 time units after it, and written 4 after it.
/// </summary>
public sealed partial class Gen
{
    List<Sig> Events(List<Sig> sigs, List<string> decl, List<List<string>> items)
    {
        List<Sig> made = []; Ctx At(Edges not, params (string, Ty)[] own) => new(Settled(sigs, not), locals: [.. own]);
        Sig Reg(Ty t, Edges src) { var s = new Sig(New("r"), t, src); decl.Add($"{s.Decl()} = {Init(t)};"); made.Add(s); return s; }
        // A register that changes as a whole, once at each rising edge.
        Sig Steady(Ty t) { var s = new Sig(New("r"), t, Edges.P); decl.Add($"{s.Decl()} = {Init(t)};"); made.Add(s); items.Add([$"always_ff @(posedge clk) {s.Name} <= {Value(t, 2, At(Edges.p))};"]); return s; }
        string Mix(string into, string e) => $"{into} = {{{into}[30:0], {into}[31]}} ^ ({e});";
        void Start(IEnumerable<string> own, IEnumerable<string> body, string how = "forever") => items.Add([$"initial begin : {New("pr")}", .. own.In(), $"  {how} begin", .. body.In(4), "  end", "end"]);

        // Verilator 5.050 loses `->>` and events that a task waits for as an argument. It refuses other names of an event, assignments with a
        // repeated event, and to suspend a process. Of an
        // assignment to a text it ignores the delay, and it mixes up the bits of one to a concatenation. All of these are written only with --known-faults.
        // An event, declared alone, in an array, in an object or as another name of one.
        (string Name, string Same) Event()
        {
            string e = New("ev"), o = New("ev");
            switch (Pick("one", "one", "array", "object", knownFaults ? "alias" : "one"))
            {
                case "array": decl.Add($"event {e} [3];"); var i = Between(0, 2); return ($"{e}[{i}]", $"{e}[{i}]");
                case "object": decl.AddRange([$"class {e}_c;", "  event done;", "  int n = 0;", "endclass", $"{e}_c {e} = new;"]); return ($"{e}.done", $"{e}.done");
                case "alias": decl.AddRange([$"event {e};", $"event {o} = {e};"]); return (e, o);
                default: decl.Add($"event {e};"); return (e, e);
            }
        }

        void Assignments()
        {
            // Where the value goes, how that is declared, its type, and how all of it is folded into a register.
            var t = PackedType(); string x = New("x"), n = New("n"); var idle = At(Edges.p); string place = "", fold = $"$countones({x})", start = "";
            var kind = Pick("whole", "whole", "bits", "element", "field", "queue", "map", "object", knownFaults ? "text" : "bits", knownFaults ? "two" : "whole"); Ty into = t;
            string Index(int size) => $"((32'(unsigned'({Value(new Vec(4), 1, idle)}))) % {size})";
            switch (kind)
            {
                case "bits": into = new Vec(4); start = $"logic [39:0] {x} = {Init(new Vec(40))};"; place = $"{x}[{Index(37)} +: 4]"; fold = $"32'({x}[31:0]) + 32'({x}[39:32])"; break;
                case "element": start = $"{t.Decl()} {x} [5] = '{{default: {Init(t)}}};"; place = $"{x}[{Index(5)}]"; fold = $"{n} ^ {string.Join(" ^ ", Enumerable.Range(0, 5).Select(i => $"($countones({x}[{i}]) << {i})"))}"; break;
                case "field": start = $"struct {{{t.Decl()} a; int b;}} {x} = '{{{Init(t)}, 0}};"; place = $"{x}.a"; fold = $"$countones({x}.a)"; break;
                case "queue": start = $"{t.Decl()} {x} [$] = '{{{Init(t)}, {Init(t)}, {Init(t)}}};"; place = $"{x}[{Index(3)}]"; fold = $"$countones({x}[0]) + 256 * $countones({x}[2])"; break;
                case "map": into = INT; start = $"int {x} [int] = '{{0: 5}};"; place = $"{x}[{Index(6)}]"; fold = $"{x}.sum() + {x}.num()"; break;
                case "object": decl.AddRange([$"class {x}_c;", $"  {t.Decl()} a = {Init(t)};", "endclass"]); start = $"{x}_c {x} = new;"; place = $"{x}.a"; fold = $"$countones({x}.a)"; break;
                case "text": start = $"string {x} = \"start\";"; place = x; fold = $"{x}.len() * 256 + 32'({x}.getc(0))"; break;
                case "two": into = new Vec(12); start = $"logic [7:0] {x} = 8'h5a, {x}_ = 8'h33;"; place = $"{{{x}[5:0], {x}_[6:1]}}"; fold = $"32'({{{x}, {x}_}})"; break;
                default: start = $"{t.Decl()} {x} = {Init(t)};"; place = x; break;
            }
            decl.Add(start); string Get(Ctx c) => kind == "text" ? $"$sformatf(\"%0d\", {Value(new Vec(9), 2, c)})" : Value(into, 2, c);
            // The delay ends 4 time units after an edge. Events end at a falling edge, and then the store is one that others read later.
            var stays = kind is "queue" or "map" or "object" or "text"; var blocking = stays || P(0.5); var count = Between(2, 3); var width = New("d");
            var wait = Pick("#4", "#4", "#14", $"#({width})", "#(2 + 2)", "@(negedge clk)", "@(posedge clk or negedge clk)", knownFaults ? $"repeat ({count}) @(negedge clk)" : "@(negedge clk)", knownFaults ? $"repeat ({width} - 2) @(negedge clk)" : "#4");
            // Verilator 5.050 loses a value that still waits when the next one is stored, and the next edge comes after 10.
            if (!blocking && !knownFaults && wait == "#14") wait = "#4";
            if (wait.Contains(width)) decl.Add($"int {width} = 4;");
            // An index is read before the wait, like the value.
            Start([], [$"@(posedge clk);", $"{place} {(blocking ? "=" : "<=")} {wait} {Get(idle)};", .. P(0.3) ? [$"if ({Bit(2, At(Edges.T | Edges.n))}) @(posedge clk);"] : new List<string>()], Pick("forever", "forever", $"repeat ({Between(10, 50)})"));
            var r = Reg(INT, Edges.P); items.Add([$"always @(posedge clk) begin : {New("b")}", $"  automatic int {n} = {r.Name};", $"  {r.Name} <= {{{n}[30:0], {n}[31]}} ^ ({fold});", "end"]);
        }

        void Named()
        {
            var t = NewType(); var (e, same) = Event(); var v = New("v"); decl.Add($"{new Sig(v, t).Decl()} = {Init(t)};"); var early = At(Edges.T);
            var send = Pick($"-> {e};", $"-> {e};", knownFaults ? $"->> {e};" : $"-> {e};", knownFaults ? $"->> #5 {e};" : $"-> {e};");
            Start([], ["@(posedge clk); #4;", $"{v} = {Value(t, 2, early)};", $"if ({Bit(2, early)}) {send}"]);
            for (var left = Between(1, 3); left > 0; left--)
            {
                // The sender writes v before its event and then waits for the next edge.
                var number = P(0.5); var r = Reg(number ? INT : PackedType(), Edges.T); var c = At(Edges.T, (v, t));
                var store = number ? Mix(r.Name, $"32'({Value(new Vec(8), 2, c)}) + 32'($time) * 3") : $"{r.Name} = {Value(r.T, 2, c)};";
                switch (Pick("at", "at", "always", "or", "if", "triggered", knownFaults ? "task" : "at", "repeat"))
                {
                    case "at": Start([], [$"@({same});", store]); break;
                    case "always": items.Add([$"always @({same}) {store}"]); break;
                    case "or": var (e2, _) = Event(); Start([], ["@(negedge clk); #4;", $"if ({Bit(2, early)}) -> {e2};"]); items.Add([$"always @({same} or {e2}) {store}"]); break;
                    case "if": var q = Steady(new Vec(3)); items.Add([$"always @({same} iff {q.Name}[{Between(0, 2)}]) {store}"]); break;
                    case "triggered": Start([], [$"wait ({same}.triggered);", store, "@(negedge clk);"]); break;
                    case "task": var f = New("et"); items.Add([$"task automatic {f}(event a, input int k);", "  repeat (k) @(a);", "endtask"]); Start([], [$"{f}({same}, {Between(1, 3)});", store]); break;
                    default: Start([], [$"repeat ({Between(2, 4)}) @({same});", store]); break;
                }
            }
        }

        void Changes()
        {
            var q = Steady(PackedType()); var w = q.T is Vec { Word: null } vec ? vec.At(Between(0, vec.W - 1)) : null; var r = Reg(INT, Edges.T);
            string bit = w is not null && ((Vec)q.T).W > 1 ? $"{q.Name}[{w}]" : $"(^{q.Name})";
            var on = Pick(q.Name, q.Name, $"posedge {bit}", $"negedge {bit}", $"edge {bit}", $"posedge {bit} or negedge clk", $"posedge {bit} iff cyc_{q.Name}[0]");
            if (on.Contains("cyc_")) { decl.Add($"logic [3:0] cyc_{q.Name} = 0;"); items.Add([$"always_ff @(negedge clk) cyc_{q.Name} <= cyc_{q.Name} + 1;"]); }
            List<string> body = [$"@({on});", "#4;", Mix(r.Name, $"32'({Value(new Vec(16), 2, At(Edges.T))}) + 32'($time)")];
            if (P(0.4)) items.Add([$"always @({on}) begin", .. body.Skip(1).In(), "end"]); else Start([], body);
        }

        void Stopped()
        {
            var r = Reg(INT, Edges.T); string b = New("bl"), p = New("p"), i = New("i"); var c = At(Edges.T); string Add(int k) => Mix(r.Name, $"32'({Value(new Vec(8), 2, c)}) + {k}");
            string Edge() => "@(posedge clk); #4;";
            switch (Pick("self", "self", "loop", "other", "kill", knownFaults ? "await" : "kill", "suspend", "fork", "task"))
            {
                case "self": Start([], [$"begin : {b}", $"  {Edge()}", $"  {Add(1)}", $"  if ({Bit(2, c)}) disable {b};", $"  {Edge()}", $"  {Add(2)}", "end", Edge(), Add(3)]); break;
                case "loop":
                    Start([], [$"for (int {i} = 0; {i} < {Between(2, 5)}; {i}++) begin : {b}", $"  {Edge()}", $"  if ({Bit(1, c)}) {Pick("continue", $"disable {b}")};", $"  if ({i} == 3 && {Bit(1, c)}) break;", $"  {Mix(r.Name, $"32'({Value(new Vec(8), 2, c)}) + {i}")}", "end", Edge(), Add(4)]); break;
                case "other":   // stops another process in its block, at a time when that waits
                    items.Add([$"initial forever begin", $"  begin : {b}", $"    repeat ({Between(2, 4)}) begin", $"      {Edge()}", $"      {Add(5)}", "    end", "  end", $"  {Edge()}", "end"]);
                    Start([], ["@(negedge clk); #3;", $"if ({Bit(2, At(Edges.Q))} && $time % 70 > 40) disable {b};"]); break;
                case "task":
                    var f = New("st"); items.Add([$"task {f};", $"  {Edge()}", $"  {Add(6)}", $"  if ({Bit(2, c)}) {Pick("return", $"disable {f}")};", $"  {Edge()}", $"  {Add(7)}", "endtask"]); Start([], [$"{f};", Edge(), Add(8)]); break;
                case "fork":
                    Start([], ["fork", $"  begin repeat ({Between(1, 4)}) @(posedge clk); #4; {Add(9)} end", $"  begin : {b} repeat ({Between(5, 6)}) @(posedge clk); #4; {Add(10)} end", Pick("join_any", "join_none"), $"repeat ({Between(1, 3)}) @(negedge clk); #4;", "disable fork;", Edge(), Add(11)]); break;
                default:
                    decl.Add($"process {p};"); var how = Pick("kill", knownFaults ? "await" : "kill", knownFaults ? "suspend" : "kill"); var many = Between(2, 4);
                    List<string> child = [$"  begin", $"    {p} = process::self();", $"    repeat ({many}) begin", $"      {Edge()}", $"      {Add(12)}", "    end", "  end"];
                    List<string> stop = how == "kill" ? [$"repeat ({Between(1, 6)}) @(negedge clk); #3;", $"if ({p}.status() != process::FINISHED) {p}.kill();", Edge(), Mix(r.Name, $"{p}.status() == process::KILLED ? 77 : 88")]
                        : how == "await" ? [$"{p}.await();", Mix(r.Name, $"32'($time)"), Edge(), Add(13)]
                        : ["@(negedge clk); #3;", $"{p}.suspend();", $"repeat ({Between(1, 3)}) @(negedge clk); #3;", $"{p}.resume();", $"{p}.await();", Edge(), Add(14)];
                    Start([], ["fork", .. child, "join_none", "@(negedge clk);", .. stop]); break;
            }
        }

        for (var left = Between(1, 3); left > 0; left--) switch (Pick("assign", "assign", "named", "named", "change", "stop", "stop")) { case "assign": Assignments(); break; case "named": Named(); break; case "change": Changes(); break; default: Stopped(); break; }
        return Known(made, decl, items);
    }
}
