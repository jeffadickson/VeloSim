namespace RandomDesigns;

/// <summary>Whole small chips, because faults often hide where parts meet.</summary>
public sealed partial class Hardware
{
    /// <summary>
    /// Some processors, each with its own random program and a cache. All caches share one memory through an arbiter. What a processor puts out goes
    /// through a queue to a part with another clock. A timer counts beside them. Each processor has its own part of the memory, so its results don't
    /// depend on the others, although all of them wait for each other.
    /// </summary>
    void Chip()
    {
        int cores = Size("CORES", 1, 2, 2, 3, 4), pipes = Size("PIPES", Range(0, 15)), xlen = 8 * Size("BYTES", 1, 2, 3, 4, 4, 8), regs = 1 << Size("REGBITS", 2, 3, 4), opbits = Size("OPCODE", 4, 5, 6, 7), imm = Size("IMM", 6, 7, 8, 10, 12), zero = Size("ZERO", 0, 1), length = Size("LENGTH", Range(1, 150));
        int sets = Size("SETBITS", 0, 1, 2, 3), ways = 1 << Size("WAYBITS", 0, 1, 1, 2), line = Size("LINEBITS", 0, 1, 2), tag = Size("TAGBITS", 1, 2, 3), back = Size("BACK", 0, 1), policy = Size("POLICY", 0, 1), style = Size("STYLE", 0, 0, 1), wait = Size("WAIT", 0, 1, 3), slow = Size("OUTCLOCK", Range(2, 13)), period = Size("PERIOD", 3, 10, 64, 100), async = Size("ASYNC", 0, 1);
        int ramw = sets + line + tag, rb = Log2(regs), iw = opbits + 3 * rb + imm, cb = Math.Max(1, Log2(cores)); Codes(opbits);
        pipes &= (1 << cores) - 1; ulong mulk = body.Next() | 1, addk = body.Next();
        var programs = Enumerable.Range(0, cores).Select(_ => { var p = Program(length, regs, imm, zero); p.Insert(p.Count - 1, new("OUT", 0, 1, 0, 0)); return p; }).ToList(); var pw = Log2(programs.Max(p => p.Count) + 1);
        var right = programs.Select((p, c) => Execute(p, xlen, regs, imm, zero, pw, [.. Enumerable.Range(0, 1 << ramw).Select(i => Start(c << ramw | i, xlen, mulk, addk))])).ToList();
        int outs = right.Max(r => r.Outs.Count), db = Math.Max(1, Log2(outs + 1));

        Parts(async); if (pipes != (1 << cores) - 1) Simple(async); if (pipes != 0) Pipeline(async);
        Ram(mulk, addk, async); CacheUnit(style, async); Queue(async); Switching(async);
        Line($$"""
            // Gives the memory to one cache at a time, until it has its word.
            module bus #(parameter int N = 2, parameter int AW = 8, parameter int W = 8)
              (input logic clk, input logic rst, input logic [N-1:0] req, input logic [N-1:0] put, input logic [N*AW-1:0] at, input logic [N*W-1:0] d, output logic [N-1:0] ack,
              output logic mreq, output logic mput, output logic [AW-1:0] mat, output logic [W-1:0] md, input logic mack);
              logic busy;
              logic [N-1:0] owner;
              wire [N-1:0] pick;
              turns #(.N(N)) a (.clk(clk), .rst(rst), .req(req), .taken(!busy), .grant(pick));
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin busy <= 1'b0; owner <= '0; end
                else if (!busy) begin busy <= |req; owner <= pick; end
                else if (mack) busy <= 1'b0;
              assign mreq = busy;
              assign ack = owner & {N{mack} };
              always_comb begin
                mput = 1'b0;
                mat = '0;
                md = '0;
                for (int i = 0; i < N; i++) if (owner[i]) begin mput = put[i]; mat = at[i*AW +: AW]; md = d[i*W +: W]; end
              end
            endmodule
            module timer #(parameter int PERIOD = 10) (input logic clk, input logic rst, output logic tick, output logic [15:0] ticks);
              logic [$clog2(PERIOD)-1:0] count;
              assign tick = count == PERIOD - 1;
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin count <= '0; ticks <= '0; end
                else begin count <= tick ? '0 : count + 1'b1; if (tick) ticks <= ticks + 1'b1; end
            endmodule
            module t;
              localparam int CORES = {{cores}}, XLEN = {{xlen}}, RB = {{rb}}, IMM = {{imm}}, PW = {{pw}}, IW = {{iw}}, RAMW = {{ramw}}, ZERO = {{zero}}, CB = {{cb}}, DB = {{db}}, OUTS = {{Math.Max(1, outs)}};
              localparam logic [3:0] PIPES = {{Hex(4, (ulong)pipes)}};
              localparam int AW = CB + RAMW;
            """);
        Bench((int)Math.Min(50_000_000, right.Sum(r => r.Retired) * (10 + (2 << line) * (wait + 5)) + (cores << ramw) * (10 + (2 << line) * (wait + 5)) + outs * slow * 2L + 500));
        const string ports = ".clk(clk), .rst(rst), .at(at), .word(word), .halted(halted), .retire(retire), .rpc(rpc), .value(value), .we(we), .rd(rd), .rs(rs), .rt(rt), .ra(ra), .rb(rb), .go(go), .store(store), .addr(addr), .d(d), .done(done), .q(q)", with = ".XLEN(XLEN), .RB(RB), .IMM(IMM), .PW(PW), .IW(IW), .RAMW(RAMW), .ZERO(ZERO)";
        string one = $"simple #({with}) c ({ports});", two = $"pipeline #({with}) c ({ports});";
        Line($$"""
              logic oclk = 0;
              always #{{slow}} oclk = ~oclk;
              logic [IW-1:0] rom [0:(CORES<<PW)-1];
              logic [XLEN-1:0] last [0:(CORES<<RB)-1];
              logic [XLEN-1:0] outs [0:CORES*OUTS-1];
              logic [31:0] many [0:CORES-1];
              logic [31:0] retired [0:CORES-1];
              logic [63:0] sums [0:CORES-1];
              logic [63:0] alls [0:CORES-1];
              logic [CORES-1:0] ended = '0;
              wire [CORES-1:0] req, put, ack;
              wire [CORES*AW-1:0] ats;
              wire [CORES*XLEN-1:0] gives;
              wire mreq, mput, mack, tick;
              wire [AW-1:0] mat;
              wire [XLEN-1:0] md, mq;
              wire [15:0] ticks;
              int clocks = 0;
              bus #(.N(CORES), .AW(AW), .W(XLEN)) b (.clk(clk), .rst(rst), .req(req), .put(put), .at(ats), .d(gives), .ack(ack), .mreq(mreq), .mput(mput), .mat(mat), .md(md), .mack(mack));
              ram #(.BUS(XLEN), .AW(AW), .WAIT({{wait}})) m (.clk(clk), .rst(rst), .req(mreq), .we(mput), .addr(mat), .d(md), .ack(mack), .q(mq));
              timer #(.PERIOD({{period}})) tm (.clk(clk), .rst(rst), .tick(tick), .ticks(ticks));
              always @(posedge clk) if (!rst) clocks = clocks + 1;
              initial for (int i = 0; i < (CORES << PW); i++) rom[i] = '0;
            """);
        // Not with the zeros above in one block: this one starts after time 0.
        Line("  initial begin\n    #1;");
        for (var c = 0; c < cores; c++) for (var i = 0; i < programs[c].Count; i++) Line($"    rom[{(c << pw) + i}] = {Hex(iw, Word(programs[c][i], rb, imm))};");
        Line("  end");
        Fill("last", xlen, [.. right.SelectMany(r => r.R)]); Fill("outs", xlen, [.. right.SelectMany(r => r.Outs.Concat(Enumerable.Repeat(0UL, Math.Max(1, outs) - r.Outs.Count)))]); Fill("many", 32, [.. right.Select(r => (ulong)r.Outs.Count)]);
        Fill("retired", 32, [.. right.Select(r => (ulong)r.Retired)]); Fill("sums", 64, [.. right.Select(r => r.Sum)]); Fill("alls", 64, [.. right.Select(r => r.All)]);
        Line($$"""
              genvar g;
              generate
                for (g = 0; g < CORES; g = g + 1) begin : core
                  wire [PW-1:0] at, rpc;
                  wire [IW-1:0] word = rom[(g << PW) + int'(at)];
                  wire [IW-1:0] now = rom[(g << PW) + int'(rpc)];
                  wire halted, retire, we, go, store, done, full, empty;
                  wire [XLEN-1:0] value, ra, rb, d, q, o;
                  wire [RB-1:0] rd, rs, rt;
                  wire [RAMW-1:0] addr, cat;
                  wire [31:0] hits, evicted;
                  wire [DB:0] room;
                  logic look = 0;
                  logic [RAMW-1:0] place = '0;
                  int count = 0, taken = 0;
                  logic [63:0] sum = '0, all = '0;
                  {{(pipes == 0 ? one : pipes == (1 << cores) - 1 ? two : $"if (PIPES[g]) begin : fast\n        {two}\n      end else begin : slow\n        {one}\n      end")}}
                  registers #(.XLEN(XLEN), .RB(RB)) f (.clk(clk), .rst(rst), .we(we), .rd(rd), .d(value), .rs(rs), .rt(rt), .a(ra), .b(rb));
                  // After the program the testbench reads the memory through the cache, which may hold newer words.
                  cache #(.XLEN(XLEN), .SB({{sets}}), .WAYS({{ways}}), .LB({{line}}), .TB({{tag}}), .BACK({{back}}), .POLICY({{policy}})) h (.clk(clk), .rst(rst), .go(halted ? look : go), .we(!halted && store), .strobe('1), .addr(halted ? place : addr), .d(d),
                    .done(done), .q(q), .req(req[g]), .put(put[g]), .at(cat), .give(gives[g*XLEN +: XLEN]), .ack(ack[g]), .back(mq), .hits(hits), .evicted(evicted));
                  assign ats[g*AW +: AW] = {CB'(g), cat};
                  wire leaves = retire && !halted && now[IW-1 -: isa::OPW] == isa::OUT;
                  queue #(.WIDTH(XLEN), .DB(DB), .CROSS(1), .STAGES(2), .AHEAD(1)) w (.wclk(clk), .rclk(oclk), .rst(rst), .put(leaves), .d(value), .full(full), .room(room), .get(!empty), .empty(empty), .q(o));
                  always @(negedge oclk) if (!rst && !empty) begin
                    check(g * 100000 + taken, 64'(o), 64'(outs[g*OUTS+taken]));
                    if (g == 0 && taken % 8 == 1) $display("%0d %h", taken, o);
                    taken = taken + 1;
                  end
                  always @(negedge clk) if (!rst && retire && !halted) begin
                    sum = {sum[62:0], sum[63]} ^ 64'(value) ^ (64'(rpc) << 20);
                    count = count + 1;
                  end
                  initial begin
                    wait (halted);
                    @(negedge clk);
                    check(g * 100000 + 90001, 64'(count), 64'(retired[g]));
                    check(g * 100000 + 90002, sum, sums[g]);
                    for (int i = 0; i < (1 << RB); i++) check(g * 100000 + 91000 + i, 64'(f.r[i]), 64'(last[(g<<RB)+i]));
                    for (int i = 0; i < (1 << RAMW); i++) begin
                      place = RAMW'(i);
                      look = 1;
                      do @(negedge clk); while (!done);
                      all = {all[62:0], all[63]} ^ 64'(q);
                      look = 0;
                      @(negedge clk);
                    end
                    check(g * 100000 + 90003, all, alls[g]);
                    wait (taken == int'(many[g]));
                    ended[g] = 1'b1;
                  end
                end
              endgenerate
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                wait (&ended);
                repeat (3) @(negedge clk);
                check(-1, 64'(ticks), 64'(16'(clocks / {{period}})));
            """);
        Finish(); Line("  end\nendmodule");
    }
}
