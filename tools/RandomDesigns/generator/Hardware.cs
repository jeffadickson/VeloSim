using System.Text;
using System.Text.RegularExpressions;

namespace RandomDesigns;

/// <summary>
/// Working hardware of known kinds instead of random logic: state machines, serial ports, processors and Fourier transforms, each with random
/// sizes. The testbench has the same parameters as the design and knows the right answers, which this program calculates in another way: it runs
/// the machine, the program or the transform itself. A wrong answer prints a line with RULE, so a fault shows even where all simulators agree.
///
///     generator SEED --with hardware                        any kind
///     generator SEED --with hardware:cpu                    this kind: one of Kinds
///     generator SEED --with hardware:cpu:XLEN=8,BUS=8       with these sizes, and the others as the seed has them
///
/// The first line of a design has its seed, kind and sizes, so it can be made again with smaller ones (Smaller). Icarus can read all of them.
/// </summary>
public sealed partial class Hardware
{
    public const string Mark = "// hardware ";
    static readonly string[] Kinds = ["fsm", "long", "uart", "cpu", "cpu", "cpu", "fft", "fifo", "fifo", "cache", "cache", "arbiter", "crossbar", "network", "repair", "cipher", "packer", "checksum", "multiplier", "divider", "float", "float", "chip", "chip", "chip"];

    /// <summary>Random numbers. Each part of a design has its own, so that another size changes nothing else than it must.</summary>
    sealed class Dice(ulong state)
    {
        public ulong Next() { state += 0x9E3779B97F4A7C15; var z = state; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9; z = (z ^ (z >> 27)) * 0x94D049BB133111EB; return z ^ (z >> 31); }
        public int Below(int n) => (int)(Next() % (ulong)n);
        public int Between(int a, int b) => a + Below(b - a + 1);
        public bool P(double p) => Next() % 1_000_000 < p * 1_000_000;
        public T Pick<T>(params T[] of) => of[Below(of.Length)];
    }

    readonly string kind; readonly long seed; readonly Dictionary<string, int> sizes; readonly List<(string Name, int Value)> used = [];
    readonly Dice dice; readonly Dice body; readonly StringBuilder o = new();

    Hardware(long seed, string kind, Dictionary<string, int> sizes)
    {
        (this.seed, this.sizes) = (seed, sizes); var first = new Dice((ulong)seed * 7919 + 13);
        this.kind = kind == "" ? first.Pick(Kinds) : kind; dice = new(first.Next()); body = new(first.Next());
    }

    /// <summary>The design for a seed. what: "hardware", "hardware:KIND" or "hardware:KIND:NAME=VALUE,..."</summary>
    public static string Make(long seed, string what) => Of(seed, what).Text();
    static Hardware Of(long seed, string what)
    {
        var p = what.Split(':'); Dictionary<string, int> sizes = [];
        foreach (var x in p.Length > 2 ? p[2].Split(',') : []) { var e = x.Split('='); if (e.Length != 2 || !int.TryParse(e[1], out var v)) throw new Failed($"{x} is no size"); sizes[e[0]] = v; }
        return new Hardware(seed, p.Length > 1 ? p[1] : "", sizes);
    }

    /// <summary>A size: one of these values by chance, or what was asked for.</summary>
    int Size(string name, params int[] of)
    {
        var v = dice.Pick(of);   // drawn in any case, so that the other sizes stay the same
        if (sizes.TryGetValue(name, out var asked)) v = of.Contains(asked) || of.Length > 1 && asked >= of.Min() && asked <= of.Max() ? asked : throw new Failed($"{name} can't be {asked}");
        used.Add((name, v)); return v;
    }
    static int[] Range(int a, int b) => [.. Enumerable.Range(a, b - a + 1)];
    void Line(string text) => o.Append(text).Append('\n');
    static int Log2(int n) { var k = 0; while (1 << k < n) k++; return k; }
    static ulong Mask(int w) => w >= 64 ? ulong.MaxValue : (1UL << w) - 1;
    static string Hex(int w, ulong v) => $"{w}'h{v & Mask(w):x}";
    static long Signed(ulong v, int w) => (long)(v << (64 - w)) >> (64 - w);

    string Text()
    {
        switch (kind) { case "fsm": Fsm(false); break; case "long": Fsm(true); break; case "uart": Uart(); break; case "cpu": Cpu(); break; case "fft": Fft(); break; case "fifo": Fifo(); break; case "cache": Cache(); break; case "arbiter": Arbiter(); break; case "crossbar": Crossbar(); break; case "network": Network(); break;
            case "multiplier": Multiplier(); break; case "divider": Divider(); break; case "float": Float(); break; case "repair": Repair(); break; case "cipher": Cipher(); break; case "packer": Packer(); break; case "checksum": Checksum(); break; case "chip": Chip(); break;
            default: throw new Failed($"no kind of hardware: {kind}"); }
        foreach (var n in sizes.Keys) if (used.All(u => u.Name != n)) throw new Failed($"{kind} has no size {n}");
        return $"{Mark}{seed} {kind} {string.Join(" ", used.Select(u => $"{u.Name}={u.Value}"))}\n{o}";
    }

    /// <summary>Whether t.sv in this folder is hardware.</summary>
    public static bool Is(string folder) => File.ReadLines(Path.Combine(folder, "t.sv")).First().StartsWith(Mark);

    /// <summary>Another design of the same kind and sizes, or null if this one is no hardware.</summary>
    public static string? Again(string design, long seed) => Head().Match(design) is { Success: true } m ? Make(seed, $"hardware:{m.Groups[2].Value}:{m.Groups[3].Value.Trim().Replace(' ', ',')}") : null;

    /// <summary>Designs like this one with one size made smaller, the largest steps first. Empty for other designs.</summary>
    public static IEnumerable<string> Smaller(string design)
    {
        if (Head().Match(design) is not { Success: true } m) yield break;
        var now = m.Groups[3].Value.Split(' ', StringSplitOptions.RemoveEmptyEntries).Select(x => x.Split('=')).Select(x => (Name: x[0], Value: int.Parse(x[1]))).ToList();
        for (var i = 0; i < now.Count; i++)
            foreach (var v in new[] { 0, 1, 2, 3, 4, 8, now[i].Value / 4, now[i].Value / 2, now[i].Value * 3 / 4, now[i].Value - 1 }.Where(v => v >= 0 && v < now[i].Value).Distinct().Order())
            {
                string? less = null; var k = i;
                try { less = Make(long.Parse(m.Groups[1].Value), $"hardware:{m.Groups[2].Value}:{string.Join(",", now.Select((x, j) => $"{x.Name}={(j == k ? v : x.Value)}"))}"); } catch (Failed) { }   // not a size that this kind can have
                if (less != null) yield return less;
            }
    }
    [GeneratedRegex(@"\A// hardware (\d+) (\w+) ([^\n]*)\n")] private static partial Regex Head();

    // ---------------------------------------------------------------- parts of every testbench

    string Edge(int async) => async == 1 ? "posedge clk or posedge rst" : "posedge clk";
    string Ff() => body.Pick("always_ff", "always_ff", "always");

    /// <summary>The start of the testbench: a clock with a period of 10, the check, and an end for a design that hangs.</summary>
    void Bench(int limit)
    {
        Line("""
              logic clk = 0, rst = 1;
              int bad = 0, checks = 0;
              always #5 clk = ~clk;
              task check(input int which, input logic [63:0] got, input logic [63:0] want);
                checks = checks + 1;
                if (got !== want) begin
                  bad = bad + 1;
                  if (bad <= 5) $display("RULE check %0d at %0t: %h, and right is %h", which, $time, got, want);
                end
              endtask
            """);
        Line($"  initial begin #{limit * 10L}; $display(\"RULE it hangs after %0d checks\", checks); $finish; end");
    }
    void Finish(string indent = "    ") { Line($"{indent}$display(\"%0s after %0d checks at %0t\", bad == 0 ? \"PASS\" : \"FAIL\", checks, $time);"); Line($"{indent}$finish;"); }

    /// <summary>Fills a memory in an initial block, one line for four words.</summary>
    void Fill(string name, int w, IReadOnlyList<ulong> of)
    {
        Line("  initial begin");
        for (var i = 0; i < of.Count; i += 4) Line("    " + string.Join(" ", Enumerable.Range(i, Math.Min(4, of.Count - i)).Select(k => $"{name}[{k}] = {Hex(w, of[k])};")));
        Line("  end");
    }

    // ---------------------------------------------------------------- state machines

    /// <summary>A machine with a random table. Several can follow each other, each with the outputs of the one before at its inputs.</summary>
    void Fsm(bool vast)
    {
        int states = vast ? Size("STATES", 65, 100, 128, 200, 256, 257, 400, 512, 700, 1000, 1024, 1500, 2048, 3000, 4096) : Size("STATES", 2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 16, 17, 24, 32, 33, 48, 64), ins = vast ? Size("IN", 1, 2) : Size("IN", 1, 2, 2, 3, 3, 4), outs = Size("OUT", 1, 2, 3, 4, 7, 8, 9, 16, 24, 31, 32, 33);
        int code = vast && states > 600 ? Size("CODE", 0, 2, 3) : Size("CODE", 0, 1, 2, 3), style = Size("STYLE", 0, 1, 2), mealy = Size("MEALY", 0, 1), reg = Size("REG", 0, 1), async = Size("ASYNC", 0, 1), copies = vast ? Size("COPIES", 1, 1, 2) : Size("COPIES", 1, 1, 2, 3, 4), cycles = vast ? 64 * Size("BLOCKS", 50, 100, 200, 400, 1000) : Size("CYCLES", Range(20, 300));
        var far = vast ? body.Pick(0, 0.001, 0.02) : 0.4 * 0.7;   // how often an input leads anywhere. A long machine should also reach its last state one by one
        if (style == 1) reg = 1;   // one process stores the outputs too
        var n = 1 << ins; var next = new int[states, n]; var gives = new ulong[states, n]; int sw = code == 1 ? states : code == 3 ? Log2(states) + 2 : Math.Max(1, Log2(states));
        for (var s = 0; s < states; s++)
        {
            var same = body.Next(); var home = body.P(vast ? 0.995 : 0.7) ? (s + 1) % states : body.Below(states);   // most inputs lead to one state, so that far ones are reached
            for (var i = 0; i < n; i++) { next[s, i] = body.P(far) ? body.Below(states) : body.P(vast ? 0.1 : 0.17) ? s : home; gives[s, i] = (mealy == 1 && body.P(0.5) ? body.Next() : same) & Mask(outs); }
        }
        HashSet<ulong> taken = []; var codes = Enumerable.Range(0, states).Select(s => { if (code == 1) return (ulong)s; if (code == 2) return (ulong)(s ^ (s >> 1)); if (code == 0) return (ulong)s; ulong c; do c = body.Next() & Mask(sw); while (!taken.Add(c)); return c; }).ToArray();

        Line($"module machine #(parameter int IN = 1, parameter int OUT = 1) (input logic clk, input logic rst, input logic en, input logic [IN-1:0] in, output logic [OUT-1:0] out);");
        var init = $"S0";
        if (style == 2) Line($"  localparam int SW = {Math.Max(1, Log2(states))};\n  logic [SW-1:0] s;\n  logic [SW-1:0] next [0:{states * n - 1}];\n  logic [OUT-1:0] gives [0:{states * n - 1}];\n  wire [SW+IN-1:0] at = {{s, in}};");
        else
        {
            Line($"  typedef enum logic [{sw - 1}:0] {{{string.Concat(codes.Select((c, s) => $"{(s == 0 ? "" : s % 8 == 0 ? ",\n    " : ", ")}S{s} = {(code == 1 ? $"{sw}'h{"1248"[(int)c % 4]}{new string('0', (int)c / 4)}" : Hex(sw, c))}"))}}} state_t;");
            Line(style == 0 ? "  state_t s, n;\n  logic [OUT-1:0] o;" : "  state_t s;");
        }
        string Rows(string to, string give, string ind)
        {
            var t = new StringBuilder();
            for (var s = 0; s < states; s++)
            {
                t.Append($"{ind}S{s}: begin\n"); var all = Enumerable.Range(0, n).ToList(); var flat = all.All(i => gives[s, i] == gives[s, 0]);
                if (flat) t.Append($"{ind}  {give} {Hex(outs, gives[s, 0])};\n");
                var groups = all.GroupBy(i => (next[s, i], flat ? 0 : gives[s, i])).OrderBy(g => g.Count()).ToList();
                string What(IGrouping<(int, ulong), int> g) => flat ? $"{to} S{g.Key.Item1};" : $"begin {to} S{g.Key.Item1}; {give} {Hex(outs, g.Key.Item2)}; end";
                if (groups.Count == 1) t.Append($"{ind}  {What(groups[0])}\n");
                else if (groups.Count == 2 && groups[0].Count() == 1) t.Append($"{ind}  if (in == {ins}'d{groups[0].First()}) {What(groups[0])}\n{ind}  else {What(groups[1])}\n");
                else
                {
                    t.Append($"{ind}  case (in)\n");
                    foreach (var g in groups.SkipLast(1)) t.Append($"{ind}    {string.Join(", ", g.Select(i => $"{ins}'d{i}"))}: {What(g)}\n");
                    t.Append($"{ind}    default: {What(groups[^1])}\n{ind}  endcase\n");
                }
                t.Append($"{ind}end\n");
            }
            return t.ToString();
        }
        if (style == 0)
        {
            Line($"  {body.Pick("always_comb", "always @*")} begin\n    n = s;\n    o = '0;\n    case (s)\n{Rows("n =", "o =", "      ")}      default: n = S0;\n    endcase\n  end");
            Line($"  {Ff()} @({Edge(async)})\n    if (rst) s <= {init};\n    else if (en) s <= n;");
            Line(reg == 1 ? $"  {Ff()} @({Edge(async)})\n    if (rst) out <= '0;\n    else if (en) out <= o;" : "  assign out = o;");
        }
        else if (style == 1) Line($"  {Ff()} @({Edge(async)})\n    if (rst) begin\n      s <= {init};\n      out <= '0;\n    end else if (en) begin\n      case (s)\n{Rows("s <=", "out <=", "        ")}        default: s <= S0;\n      endcase\n    end");
        else
        {
            var all = Enumerable.Range(0, states * n).ToList();
            Fill("next", Math.Max(1, Log2(states)), [.. all.Select(k => (ulong)next[k / n, k % n])]); Fill("gives", outs, [.. all.Select(k => gives[k / n, k % n])]);
            Line($"  {Ff()} @({Edge(async)})\n    if (rst) s <= '0;\n    else if (en) s <= next[at];");
            Line(reg == 1 ? $"  {Ff()} @({Edge(async)})\n    if (rst) out <= '0;\n    else if (en) out <= gives[at];" : "  assign out = gives[at];");
        }
        Line("endmodule");

        if (vast) { Vast(states, ins, outs, copies, cycles, reg, async, next, gives); return; }
        // The right answers.
        var at = new int[copies]; var held = new ulong[copies]; List<ulong> stim = [], want = [];
        for (var c = 0; c < cycles; c++)
        {
            int rst = c < 2 || body.P(0.02) ? 1 : 0, en = body.P(0.9) ? 1 : 0, x = body.Below(n); stim.Add((ulong)(rst << (ins + 1) | en << ins | x));
            if (rst == 1 && async == 1) { Array.Clear(at); Array.Clear(held); }
            var ups = new int[copies]; var give = new ulong[copies]; var y = 0UL;
            for (var k = 0; k < copies; k++) { ups[k] = (x ^ (k == 0 ? 0 : (int)(y & (ulong)(n - 1)))) & (n - 1); give[k] = gives[at[k], ups[k]]; y = reg == 1 ? held[k] : give[k]; }
            want.Add(y);
            for (var k = 0; k < copies; k++) if (rst == 1) (at[k], held[k]) = (0, 0); else if (en == 1) (held[k], at[k]) = (give[k], next[at[k], ups[k]]);
        }

        Line($"module t;\n  localparam int IN = {ins}, OUT = {outs}, COPIES = {copies}, CYCLES = {cycles};"); Bench(cycles + 20);
        Line($"  logic en = 0;\n  logic [IN-1:0] in = '0;\n  logic [IN+1:0] stim [0:CYCLES-1];\n  logic [OUT-1:0] want [0:CYCLES-1];\n  wire [OUT-1:0] y [0:COPIES-1];");
        Row();
        Fill("stim", ins + 2, stim); Fill("want", outs, want);
        Line("  initial begin\n    for (int i = 0; i < CYCLES; i++) begin\n      @(negedge clk);\n      {rst, en, in} = stim[i];\n      #4;\n      if (i >= 2) check(i, 64'(y[COPIES-1]), 64'(want[i]));\n      if (i % 16 == 3) $display(\"%0d %h\", i, y[COPIES-1]);\n    end");
        Finish(); Line("  end\nendmodule");
    }

    void Row() => Line("""
              genvar g;
              generate
                for (g = 0; g < COPIES; g = g + 1) begin : row
                  wire [IN-1:0] x;
                  if (g == 0) assign x = in;
                  else assign x = in ^ IN'(y[g-1]);
                  machine #(.IN(IN), .OUT(OUT)) u (.clk(clk), .rst(rst), .en(en), .in(x), .out(y[g]));
                end
              endgenerate
            """);

    /// <summary>The testbench for a long run: both sides make the same random inputs, and compare a sum of all outputs every 64 clocks.</summary>
    void Vast(int states, int ins, int outs, int copies, int cycles, int reg, int async, int[,] next, ulong[,] gives)
    {
        var n = 1 << ins; var at = new int[copies]; var held = new ulong[copies]; List<ulong> want = []; var sum = 0UL; uint start = (uint)body.Next() | 1, v = start;
        for (var c = 0; c < cycles; c++)
        {
            v ^= v << 13; v ^= v >> 17; v ^= v << 5; bool rst = c < 2 || v >> 18 == 0, en = (v >> 8 & 15) != 0; var x = (int)v & (n - 1); var y = 0UL;
            if (rst && async == 1) { Array.Clear(at); Array.Clear(held); }
            var ups = new int[copies]; var give = new ulong[copies];
            for (var k = 0; k < copies; k++) { ups[k] = (x ^ (k == 0 ? 0 : (int)(y & (ulong)(n - 1)))) & (n - 1); give[k] = gives[at[k], ups[k]]; y = reg == 1 ? held[k] : give[k]; }
            for (var k = 0; k < copies; k++) if (rst) (at[k], held[k]) = (0, 0); else if (en) (held[k], at[k]) = (give[k], next[at[k], ups[k]]);
            if (c >= 2) sum = (sum << 1 | sum >> 63) ^ y;
            if (c % 64 == 63) want.Add(sum);
        }
        Line($"module t;\n  localparam int IN = {ins}, OUT = {outs}, COPIES = {copies}, CYCLES = {cycles};"); Bench(cycles + 20);
        Line($"  logic en = 0;\n  logic [IN-1:0] in = '0;\n  logic [31:0] v = 32'h{start:x};\n  logic [63:0] sum = '0;\n  logic [63:0] want [0:CYCLES/64-1];\n  wire [OUT-1:0] y [0:COPIES-1];");
        Row(); Fill("want", 64, want);
        Line("  initial begin\n    for (int i = 0; i < CYCLES; i++) begin\n      @(negedge clk);\n      v = v ^ (v << 13); v = v ^ (v >> 17); v = v ^ (v << 5);\n      rst = i < 2 || v[31:18] == 0; en = v[11:8] != 0; in = v[IN-1:0];\n      #4;\n      if (i >= 2) sum = {sum[62:0], sum[63]} ^ 64'(y[COPIES-1]);\n      if (i % 64 == 63) check(i, sum, want[i / 64]);\n      if (i % 1024 == 700) $display(\"%0d %h\", i, y[COPIES-1]);\n    end");
        Finish(); Line("  end\nendmodule");
    }

    // ---------------------------------------------------------------- serial ports

    /// <summary>A sender with a queue and a receiver, with random bits, parity, stop bits and speed. The testbench checks the line and the words.</summary>
    void Uart()
    {
        int bits = Size("BITS", 5, 6, 7, 8, 8, 9, 12, 16), parity = Size("PARITY", 0, 1, 2), stops = Size("STOPS", 1, 2), div = Size("DIV", 4, 5, 6, 7, 8, 10, 13, 16), depth = Size("DEPTH", 1, 2, 3, 4), async = Size("ASYNC", 0, 1), words = Size("WORDS", Range(1, 24));
        var data = Enumerable.Range(0, words).Select(_ => body.P(0.2) ? body.Pick(0UL, Mask(bits)) : body.Next() & Mask(bits)).ToList(); var gaps = data.Select(_ => (ulong)(body.P(0.7) ? 0 : body.Below(40))).ToList();
        Line($$"""
            module sender #(parameter int BITS = 8, parameter int PARITY = 0, parameter int STOPS = 1, parameter int DIV = 4, parameter int DEPTH = 2)
              (input logic clk, input logic rst, input logic put, input logic [BITS-1:0] word, output logic full, output logic line, output logic idle);
              typedef enum logic [2:0] {IDLE, START, DATA, CHECK, STOP} state_t;
              state_t s;
              logic [BITS-1:0] queue [0:(1<<DEPTH)-1];
              logic [DEPTH:0] head, tail;
              logic [BITS-1:0] shift;
              logic [$clog2(DIV)-1:0] tick;
              logic [$clog2(BITS+1)-1:0] count;
              logic odd;
              wire last = tick == DIV - 1;
              wire empty = head == tail;
              assign full = (head[DEPTH] != tail[DEPTH]) && (head[DEPTH-1:0] == tail[DEPTH-1:0]);
              assign idle = empty && s == IDLE;
              {{Ff()}} @(posedge clk) if (put && !full) queue[head[DEPTH-1:0]] <= word;
              {{Ff()}} @({{Edge(async)}})
                if (rst) head <= '0;
                else if (put && !full) head <= head + 1'b1;
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin
                  s <= IDLE; line <= 1'b1; tick <= '0; count <= '0; tail <= '0; shift <= '0; odd <= 1'b0;
                end else begin
                  tick <= (s == IDLE || last) ? '0 : tick + 1'b1;
                  case (s)
                    IDLE: if (!empty) begin
                      s <= START; line <= 1'b0; shift <= queue[tail[DEPTH-1:0]]; tail <= tail + 1'b1; odd <= PARITY == 2;
                    end
                    START: if (last) begin s <= DATA; line <= shift[0]; odd <= odd ^ shift[0]; shift <= shift >> 1; count <= '0; end
                    DATA: if (last) begin
                      if (count == BITS - 1) begin
                        count <= '0;
                        if (PARITY != 0) begin s <= CHECK; line <= odd; end
                        else begin s <= STOP; line <= 1'b1; end
                      end else begin count <= count + 1'b1; line <= shift[0]; odd <= odd ^ shift[0]; shift <= shift >> 1; end
                    end
                    CHECK: if (last) begin s <= STOP; line <= 1'b1; end
                    STOP: if (last) begin
                      if (count == STOPS - 1) begin s <= IDLE; count <= '0; end
                      else count <= count + 1'b1;
                    end
                    default: s <= IDLE;
                  endcase
                end
            endmodule
            module receiver #(parameter int BITS = 8, parameter int PARITY = 0, parameter int DIV = 4)
              (input logic clk, input logic rst, input logic line, output logic ready, output logic [BITS-1:0] word, output logic wrong);
              localparam int FRAME = BITS + (PARITY != 0 ? 1 : 0);
              logic [$clog2(DIV)-1:0] tick;
              logic [$clog2(FRAME+2)-1:0] count;
              logic [FRAME-1:0] shift;
              logic busy;
              wire [BITS-1:0] low = shift[BITS-1:0];
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin
                  busy <= 1'b0; tick <= '0; count <= '0; shift <= '0; ready <= 1'b0; word <= '0; wrong <= 1'b0;
                end else begin
                  ready <= 1'b0;
                  if (!busy) begin
                    if (!line) begin busy <= 1'b1; tick <= '0; count <= '0; end
                  end else begin
                    tick <= tick == DIV - 1 ? '0 : tick + 1'b1;
                    if (tick == DIV / 2 - 1) begin
                      count <= count + 1'b1;
                      if (count == 0) begin if (line) busy <= 1'b0; end
                      else if (count <= FRAME) shift <= {line, shift[FRAME-1:1]};
                      else begin
                        busy <= 1'b0; ready <= 1'b1; word <= low;
                        wrong <= !line || (PARITY != 0 && (^shift) != (PARITY == 2));
                      end
                    end
                  end
                end
            endmodule
            module t;
              localparam int BITS = {{bits}}, PARITY = {{parity}}, STOPS = {{stops}}, DIV = {{div}}, DEPTH = {{depth}}, WORDS = {{words}};
              localparam int FRAME = 1 + BITS + (PARITY != 0 ? 1 : 0) + STOPS;
            """);
        Bench((words + 3) * (bits + 5) * div + words * 50 + 50);
        Line("""
              logic put = 0;
              logic [BITS-1:0] word = '0;
              logic [BITS-1:0] data [0:WORDS-1];
              logic [7:0] gap [0:WORDS-1];
              logic [FRAME-1:0] frame [0:WORDS-1];
              wire full, line, idle, ready, wrong;
              wire [BITS-1:0] got;
              int taken = 0;
              sender #(.BITS(BITS), .PARITY(PARITY), .STOPS(STOPS), .DIV(DIV), .DEPTH(DEPTH)) tx (.clk(clk), .rst(rst), .put(put), .word(word), .full(full), .line(line), .idle(idle));
              receiver #(.BITS(BITS), .PARITY(PARITY), .DIV(DIV)) rx (.clk(clk), .rst(rst), .line(line), .ready(ready), .word(got), .wrong(wrong));
            """);
        Fill("data", bits, data); Fill("gap", 8, gaps);
        Fill("frame", 1 + bits + (parity != 0 ? 1 : 0) + stops, [.. data.Select(d => { var one = System.Numerics.BitOperations.PopCount(d) % 2 == 1; ulong f = d << 1, p = one ^ parity == 2 ? 1UL : 0; if (parity != 0) f |= p << (bits + 1); return f | Mask(stops) << (bits + 1 + (parity != 0 ? 1 : 0)); })]);
        Line("""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < WORDS; i++) begin
                  repeat (int'(gap[i])) @(negedge clk);
                  while (full) @(negedge clk);
                  put = 1; word = data[i];
                  @(negedge clk);
                  put = 0;
                end
              end
              // The line itself, in the middle of each bit.
              initial begin
                wait (!rst);
                for (int i = 0; i < WORDS; i++) begin
                  @(negedge line);
                  for (int b = 0; b < FRAME; b++) begin
                    repeat (b == 0 ? DIV / 2 : DIV) @(negedge clk);
                    check(1000 + i * 100 + b, 64'(line), 64'(frame[i][b]));
                  end
                end
              end
              always @(negedge clk) if (ready) begin
                check(taken, 64'(got), 64'(data[taken]));
                check(500 + taken, 64'(wrong), 64'd0);
                $display("%0d %h", taken, got);
                taken = taken + 1;
              end
              initial begin
                wait (taken == WORDS);
                wait (idle);
                repeat (DIV) @(negedge clk);
                check(999, 64'(taken), 64'(WORDS));
            """);
        Finish(); Line("  end\nendmodule");
    }

    // ---------------------------------------------------------------- Fourier transforms

    /// <summary>
    /// A transform of 4 to 256 complex numbers, with one butterfly that works through a memory or with all of them side by side. The right answers
    /// come from the same steps in whole numbers, and those are compared with the real transform here, so a design that is no transform is never written.
    /// </summary>
    void Fft()
    {
        int side = Size("SIDE", 0, 0, 1), log = side == 1 ? Size("LOGN", 2, 3, 4) : Size("LOGN", 2, 3, 4, 5, 6, 7, 8), dw = Size("DW", 8, 10, 12, 14, 16, 18, 24, 30), tw = Size("TW", 8, 10, 12, 14, 16, 18), round = Size("ROUND", 0, 1), late = Size("LATE", 0, 1), async = Size("ASYNC", 0, 1), frames = Size("FRAMES", 1, 2, 3);
        var n = 1 << log; var most = (1L << (dw - 1)) * 0.68; List<ulong> stim = [], want = []; long unit = 1L << (tw - 2);
        var cr = Enumerable.Range(0, n / 2).Select(k => (long)Math.Round(Math.Cos(2 * Math.PI * k / n) * unit)).ToArray(); var ci = Enumerable.Range(0, n / 2).Select(k => (long)Math.Round(-Math.Sin(2 * Math.PI * k / n) * unit)).ToArray();
        for (var f = 0; f < frames; f++)
        {
            var form = body.Below(4); double tone = body.Below(n), size = most * body.Between(30, 100) / 100;   // noise, a tone, one number that isn't 0, or all the same
            var x = Enumerable.Range(0, n).Select(i => form switch
            {
                0 => ((long)(size * (body.Below(2001) - 1000) / 1000), (long)(size * (body.Below(2001) - 1000) / 1000)),
                1 => ((long)(size * Math.Cos(2 * Math.PI * tone * i / n)), (long)(size * Math.Sin(2 * Math.PI * tone * i / n))),
                2 => i == (int)tone ? ((long)size, -(long)size) : (0L, 0L),
                _ => ((long)size, (long)-size / 2),
            }).ToArray();
            foreach (var (a, b) in x) stim.Add(((ulong)a & Mask(dw)) << dw | (ulong)b & Mask(dw));
            long[] re = new long[n], im = new long[n];
            for (var i = 0; i < n; i++) { var j = 0; for (var b = 0; b < log; b++) if ((i >> b & 1) != 0) j |= 1 << (log - 1 - b); (re[j], im[j]) = x[i]; }
            for (var s = 0; s < log; s++)
                for (var k = 0; k < n / 2; k++)
                {
                    int half = 1 << s, j = k & (half - 1), top = (k >> s) << (s + 1) | j, low = top + half, w = j << (log - 1 - s); long half1 = round == 1 ? unit / 2 : 0;
                    long pr = (re[low] * cr[w] - im[low] * ci[w] + half1) >> (tw - 2), pi = (re[low] * ci[w] + im[low] * cr[w] + half1) >> (tw - 2), ar = re[top], ai = im[top];
                    long Cut(long v) => Signed((ulong)(v + round >> 1), dw);
                    (re[top], im[top], re[low], im[low]) = (Cut(ar + pr), Cut(ai + pi), Cut(ar - pr), Cut(ai - pi));
                }
            var far = log * (2 + 2 * most / unit) + 2;   // each step loses a bit to rounding, and the factors have an error of their own
            for (var k = 0; k < n; k++)
            {
                double sr = 0, si = 0;
                for (var i = 0; i < n; i++) { double a = -2 * Math.PI * (long)k * i / n, c = Math.Cos(a), d = Math.Sin(a); sr += x[i].Item1 * c - x[i].Item2 * d; si += x[i].Item1 * d + x[i].Item2 * c; }
                if (Math.Abs(sr / n - re[k]) > far || Math.Abs(si / n - im[k]) > far) throw new InvalidOperationException($"the transform of seed {seed} is wrong at {k}: {re[k]} {im[k]} for {sr / n:0.0} {si / n:0.0}");
                want.Add(((ulong)re[k] & Mask(dw)) << dw | (ulong)im[k] & Mask(dw));
            }
        }

        Line($$"""
            module butterfly #(parameter int DW = 8, parameter int TW = 8, parameter int ROUND = 0)
              (input logic signed [DW-1:0] ar, input logic signed [DW-1:0] ai, input logic signed [DW+1:0] pr, input logic signed [DW+1:0] pi,
              output logic signed [DW-1:0] xr, output logic signed [DW-1:0] xi, output logic signed [DW-1:0] yr, output logic signed [DW-1:0] yi);
              function automatic logic signed [DW-1:0] cut(input logic signed [DW+2:0] v);
                cut = DW'((v + $signed((DW+3)'(ROUND))) >>> 1);
              endfunction
              assign xr = cut((DW+3)'(ar) + (DW+3)'(pr));
              assign xi = cut((DW+3)'(ai) + (DW+3)'(pi));
              assign yr = cut((DW+3)'(ar) - (DW+3)'(pr));
              assign yi = cut((DW+3)'(ai) - (DW+3)'(pi));
            endmodule
            module times #(parameter int DW = 8, parameter int TW = 8, parameter int ROUND = 0)
              (input logic signed [DW-1:0] br, input logic signed [DW-1:0] bi, input logic signed [TW-1:0] cr, input logic signed [TW-1:0] ci,
              output logic signed [DW+1:0] pr, output logic signed [DW+1:0] pi);
              localparam int FW = DW + TW + 1;
              localparam logic signed [FW-1:0] HALF = ROUND != 0 ? FW'(1) <<< (TW - 3) : '0;
              wire signed [FW-1:0] fr = br * cr - bi * ci + HALF;
              wire signed [FW-1:0] fi = br * ci + bi * cr + HALF;
              assign pr = (DW+2)'(fr >>> (TW - 2));
              assign pi = (DW+2)'(fi >>> (TW - 2));
            endmodule
            """);
        var head = "module fft #(parameter int LOGN = 3, parameter int DW = 8, parameter int TW = 8, parameter int ROUND = 0, parameter int LATE = 0)\n  (input logic clk, input logic rst, input logic put, input logic signed [DW-1:0] inr, input logic signed [DW-1:0] ini,\n  output logic ready, output logic valid, output logic signed [DW-1:0] outr, output logic signed [DW-1:0] outi);\n  localparam int N = 1 << LOGN;";
        Line(head);
        Line("""
              function automatic logic [LOGN-1:0] turned(input logic [LOGN-1:0] v);
                for (int i = 0; i < LOGN; i++) turned[i] = v[LOGN-1-i];
              endfunction
            """);
        if (side == 0)
        {
            Line($$"""
                  typedef enum logic [1:0] {LOAD, RUN, GIVE} state_t;
                  state_t s;
                  logic signed [DW-1:0] re [0:N-1];
                  logic signed [DW-1:0] im [0:N-1];
                  logic signed [TW-1:0] cr [0:N/2-1];
                  logic signed [TW-1:0] ci [0:N/2-1];
                  logic [LOGN-1:0] count;
                  logic [$clog2(LOGN+1)-1:0] step;
                  logic second;
                  wire [LOGN-1:0] j = count & ((LOGN'(1) << step) - 1'b1);
                  wire [LOGN-1:0] top = LOGN'(((count >> step) << (step + 1)) | j);
                  wire [LOGN-1:0] low = top | (LOGN'(1) << step);
                  wire [LOGN-1:0] turn = j << (LOGN - 1 - step);
                  wire signed [DW+1:0] pr, pi;
                  logic signed [DW+1:0] qr, qi;
                  wire signed [DW-1:0] xr, xi, yr, yi;
                  times #(.DW(DW), .TW(TW), .ROUND(ROUND)) m (.br(re[low]), .bi(im[low]), .cr(cr[turn[LOGN-2:0]]), .ci(ci[turn[LOGN-2:0]]), .pr(pr), .pi(pi));
                  butterfly #(.DW(DW), .TW(TW), .ROUND(ROUND)) b (.ar(re[top]), .ai(im[top]), .pr(LATE != 0 ? qr : pr), .pi(LATE != 0 ? qi : pi), .xr(xr), .xi(xi), .yr(yr), .yi(yi));
                  assign ready = s == LOAD;
                  {{Ff()}} @(posedge clk) begin qr <= pr; qi <= pi; end
                  {{Ff()}} @(posedge clk)
                    if (s == LOAD && put) begin re[turned(count)] <= inr; im[turned(count)] <= ini; end
                    else if (s == RUN && (LATE == 0 || second)) begin re[top] <= xr; im[top] <= xi; re[low] <= yr; im[low] <= yi; end
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin
                      s <= LOAD; count <= '0; step <= '0; second <= 1'b0; valid <= 1'b0; outr <= '0; outi <= '0;
                    end else begin
                      valid <= 1'b0;
                      case (s)
                        LOAD: if (put) begin count <= count + 1'b1; if (count == N - 1) begin s <= RUN; count <= '0; end end
                        RUN: begin
                          second <= !second;
                          if (LATE == 0 || second) begin
                            if (count == N / 2 - 1) begin
                              count <= '0;
                              if (step == LOGN - 1) begin step <= '0; s <= GIVE; end
                              else step <= step + 1'b1;
                            end else count <= count + 1'b1;
                          end
                        end
                        GIVE: begin valid <= 1'b1; outr <= re[count]; outi <= im[count]; count <= count + 1'b1; if (count == N - 1) s <= LOAD; end
                        default: s <= LOAD;
                      endcase
                    end
                """);
            Fill("cr", tw, [.. cr.Select(v => (ulong)v)]); Fill("ci", tw, [.. ci.Select(v => (ulong)v)]);
        }
        else
        {
            string Table(string name, long[] of) => $"  function automatic logic signed [TW-1:0] {name}(input int k);\n    case (k)\n{string.Join("\n", of.Select((v, k) => $"      {k}: {name} = {Hex(tw, (ulong)v)};"))}\n      default: {name} = '0;\n    endcase\n  endfunction";
            Line(Table("cosine", cr)); Line(Table("sine", ci));
            Line($$"""
                  logic [N*DW-1:0] inre, inim;
                  wire [(LOGN+1)*N*DW-1:0] re, im;
                  logic [LOGN:0] full;
                  logic [LOGN-1:0] count, place;
                  logic giving;
                  logic [N*DW-1:0] keptr, kepti;
                  assign re[N*DW-1:0] = inre;
                  assign im[N*DW-1:0] = inim;
                  assign ready = !giving && full == '0;
                  genvar s, k;
                  generate
                    for (s = 0; s < LOGN; s = s + 1) begin : step
                      for (k = 0; k < N / 2; k = k + 1) begin : wing
                        localparam int HALF = 1 << s;
                        localparam int J = k % HALF;
                        localparam int TOP = (k / HALF) * HALF * 2 + J;
                        localparam int LOW = TOP + HALF;
                        localparam logic signed [TW-1:0] CR = cosine(J << (LOGN - 1 - s));
                        localparam logic signed [TW-1:0] CI = sine(J << (LOGN - 1 - s));
                        wire signed [DW+1:0] pr, pi;
                        wire signed [DW-1:0] xr, xi, yr, yi;
                        logic signed [DW-1:0] xrq, xiq, yrq, yiq;
                        times #(.DW(DW), .TW(TW), .ROUND(ROUND)) m (.br(re[(s*N+LOW)*DW +: DW]), .bi(im[(s*N+LOW)*DW +: DW]), .cr(CR), .ci(CI), .pr(pr), .pi(pi));
                        butterfly #(.DW(DW), .TW(TW), .ROUND(ROUND)) b (.ar(re[(s*N+TOP)*DW +: DW]), .ai(im[(s*N+TOP)*DW +: DW]), .pr(pr), .pi(pi), .xr(xr), .xi(xi), .yr(yr), .yi(yi));
                        {{Ff()}} @(posedge clk) begin xrq <= xr; xiq <= xi; yrq <= yr; yiq <= yi; end
                        assign re[((s+1)*N+TOP)*DW +: DW] = LATE != 0 || s % 2 == 1 ? xrq : xr;
                        assign im[((s+1)*N+TOP)*DW +: DW] = LATE != 0 || s % 2 == 1 ? xiq : xi;
                        assign re[((s+1)*N+LOW)*DW +: DW] = LATE != 0 || s % 2 == 1 ? yrq : yr;
                        assign im[((s+1)*N+LOW)*DW +: DW] = LATE != 0 || s % 2 == 1 ? yiq : yi;
                      end
                    end
                  endgenerate
                  assign place = turned(count);
                  {{Ff()}} @(posedge clk) if (put && ready) begin inre[place*DW +: DW] <= inr; inim[place*DW +: DW] <= ini; end
                  {{Ff()}} @({{Edge(async)}})
                    if (rst) begin
                      full <= '0; count <= '0; giving <= 1'b0; valid <= 1'b0; outr <= '0; outi <= '0; keptr <= '0; kepti <= '0;
                    end else begin
                      valid <= 1'b0;
                      full <= full << 1;
                      if (put && ready) begin count <= count + 1'b1; if (count == N - 1) full <= (LOGN+1)'(1); end
                      if (full[LOGN]) begin giving <= 1'b1; keptr <= re[LOGN*N*DW +: N*DW]; kepti <= im[LOGN*N*DW +: N*DW]; end
                      if (giving) begin
                        valid <= 1'b1; outr <= keptr[DW-1:0]; outi <= kepti[DW-1:0]; keptr <= keptr >> DW; kepti <= kepti >> DW;
                        count <= count + 1'b1; if (count == N - 1) giving <= 1'b0;
                      end
                    end
                """);
        }
        Line("endmodule");
        Line($"module t;\n  localparam int LOGN = {log}, DW = {dw}, TW = {tw}, ROUND = {round}, LATE = {late}, FRAMES = {frames};\n  localparam int N = 1 << LOGN;"); Bench(frames * (n * (log + 4) * 2 + 60) + 50);
        Line($$"""
              logic put = 0;
              logic signed [DW-1:0] inr = '0, ini = '0;
              wire ready, valid;
              wire signed [DW-1:0] outr, outi;
              logic [2*DW-1:0] stim [0:FRAMES*N-1];
              logic [2*DW-1:0] want [0:FRAMES*N-1];
              int taken = 0;
              fft #(.LOGN(LOGN), .DW(DW), .TW(TW), .ROUND(ROUND), .LATE(LATE)) dut (.clk(clk), .rst(rst), .put(put), .inr(inr), .ini(ini), .ready(ready), .valid(valid), .outr(outr), .outi(outi));
            """);
        Fill("stim", 2 * dw, stim); Fill("want", 2 * dw, want);
        Line($$"""
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                for (int i = 0; i < FRAMES * N; i++) begin
                  @(negedge clk);
                  while (!ready) @(negedge clk);
                  put = 1; {inr, ini} = stim[i];
                  {{(body.P(0.5) ? "if (i % 5 == 4) begin @(negedge clk); put = 0; end" : "if (i % N == N - 1) begin @(negedge clk); put = 0; end")}}
                end
                @(negedge clk);
                put = 0;
              end
              always @(negedge clk) if (valid) begin
                check(taken, 64'({outr, outi}), 64'(want[taken]));
                if (taken % 8 == 1) $display("%0d %0d %0d", taken, outr, outi);
                taken = taken + 1;
              end
              initial begin
                wait (taken == FRAMES * N);
                repeat (3) @(negedge clk);
                check(-1, 64'(taken), 64'(FRAMES * N));
            """);
        Finish(); Line("  end\nendmodule");
    }
}
