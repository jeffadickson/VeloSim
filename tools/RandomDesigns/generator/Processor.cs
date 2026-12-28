namespace RandomDesigns;

/// <summary>Processors: a random instruction set, word size and memory, a random program that always ends, and the right result of each instruction.</summary>
public sealed partial class Hardware
{
    // An instruction set with few bits for its number leaves out the last ones.
    static readonly string[] AllOps = ["ADD", "SUB", "AND", "XOR", "ADDI", "SHI", "LD", "ST", "BEQ", "BNE", "JAL", "OUT", "HALT", "SLL", "SRA", "SLT", "OR", "SRL", "SLTU", "MUL", "XORI", "BLT", "JR"];
    readonly record struct Instruction(string Op, int Rd, int Rs, int Rt, int Imm);

    /// <summary>A program without an endless loop. The last register counts loops, the one before keeps return addresses, and 0 stays 0 until the end.</summary>
    List<Instruction> Program(int length, int regs, int imm, int zero)
    {
        List<Instruction> p = []; int count = regs - 1, link = regs - 2, last = 1; string[] sums = [.. new[] { "ADD", "SUB", "AND", "OR", "XOR", "SLL", "SRL", "SRA", "SLT", "SLTU", "MUL" }.Where(has.Contains)], jumps = [.. new[] { "BEQ", "BNE", "BLT" }.Where(has.Contains)], consts = [.. new[] { "ADDI", "ADDI", "XORI", "SHI" }.Where(has.Contains)];
        int From() => body.P(0.45) ? last : body.Below(regs);   // mostly the newest result, which a pipeline has to forward
        int To() => last = zero == 1 && body.P(0.05) ? 0 : body.Between(1, Math.Max(1, regs - 3));
        int Any() => body.Between(-(1 << (imm - 1)), (1 << (imm - 1)) - 1);
        void One()
        {
            int a = From(), b = From(), k = body.Below(100);
            p.Add(k < 50 ? new(body.Pick(sums), To(), a, b, 0) : k < 68 ? new(body.Pick(consts), To(), a, 0, Any()) : k < 82 ? new("LD", To(), body.P(0.3) ? 0 : a, 0, Any()) : k < 95 ? new("ST", 0, body.P(0.3) ? 0 : a, b, Any()) : new("OUT", 0, a, 0, 0));
        }
        void Some(int n) { for (var i = 0; i < n; i++) One(); }
        void Skip() { var n = body.Between(1, 6); p.Add(new(body.Pick(jumps), 0, From(), From(), n)); Some(n - 1); }
        for (var r = 1; r <= Math.Min(regs - 3, 8); r++) for (var i = 0; i < 2; i++) p.Add(new("SHI", r, r, 0, Any()));
        while (p.Count < length)
            switch (body.Below(8))
            {
                case 0: case 1: Skip(); break;
                case 2:
                {
                    p.Add(new("ADDI", count, 0, 0, body.Between(1, 12))); var top = p.Count;
                    for (var i = body.Between(1, 3); i > 0; i--) { Some(body.Below(5)); if (body.P(0.4)) Skip(); }
                    One(); p.Add(new("ADDI", count, count, 0, -1)); if (body.P(0.5)) One();
                    p.Add(new("BNE", 0, count, 0, top - p.Count)); break;
                }
                case 3: { var n = body.Between(1, 6); p.Add(new("JAL", To(), 0, 0, n)); Some(n - 1); break; }
                case 4 when has.Contains("JR"):
                {
                    p.Add(new("JAL", link, 0, 0, 2)); var n = body.Between(1, 8); p.Add(new("JAL", 1, 0, 0, n + 2)); Some(n); p.Add(new("JR", 0, link, 0, 0)); break;
                }
                default: Some(body.Between(1, 8)); break;
            }
        if (zero == 0) { p.Add(new("ADDI", 0, 1, 0, 3)); p.Add(new("ADD", 1, 0, 0, 0)); p.Add(new("OUT", 0, 0, 0, 0)); }
        p.Add(new("HALT", 0, 0, 0, 0)); return p;
    }

    void Cpu()
    {
        int xlen = Size("XLEN", 8, 12, 16, 16, 24, 32, 32, 48, 64), regs = 1 << Size("REGBITS", 2, 3, 4, 5), opbits = Size("OPCODE", 4, 5, 6, 7, 8), imm = Size("IMM", 6, 7, 8, 10, 12, 16), ramw = Size("RAMBITS", 3, 4, 5, 6, 8, 10);
        int beats = 1 << Size("BEATBITS", 0, 0, 1, 2), wait = Size("WAIT", 0, 0, 1, 2, 3), build = Size("BUILD", 0, 1, 1, 2, 2), zero = Size("ZERO", 0, 1), async = Size("ASYNC", 0, 1), length = Size("LENGTH", Range(1, 200));
        int bus = xlen / beats, rb = Log2(regs), iw = opbits + 3 * rb + imm;
        if (gpu) { Codes(opbits); Parts(async); Simple(async); Pipeline(async); CpuOnGpu(xlen, rb, imm, ramw, wait, zero, async); return; }
        Codes(opbits); var p = Program(length, regs, imm, zero); var pw = Log2(p.Count + 1);

        ulong mulk = body.Next() | 1, addk = body.Next();
        var ram = Enumerable.Range(0, 1 << ramw).Select(i => { var w = 0UL; for (var b = 0; b < beats; b++) w |= (((ulong)(i * beats + b) * mulk + addk) >> 7 & Mask(bus)) << (b * bus); return w; }).ToArray();
        var right = Execute(p, xlen, regs, imm, zero, pw, ram); var (pcs, values, _, r, sum, all, retired) = right;
        Parts(async); if (build != 1) Simple(async); if (build != 0) Pipeline(async);
        Line($$"""
            // Takes a word over a narrower bus, piece by piece. go stays until done, which is on for one clock.
            module access #(parameter int XLEN = 32, parameter int BEATS = 1, parameter int RAMW = 4, parameter int WAIT = 0)
              (input logic clk, input logic rst, input logic go, input logic we, input logic [RAMW-1:0] addr, input logic [XLEN-1:0] d, output logic done, output logic [XLEN-1:0] q);
              localparam int BUS = XLEN / BEATS;
              localparam int AW = RAMW + $clog2(BEATS);
              logic [3:0] beat;
              wire ack;
              wire [BUS-1:0] piece;
              wire [AW-1:0] at = AW'(addr) * AW'(BEATS) + AW'(beat);
              ram #(.BUS(BUS), .AW(AW), .WAIT(WAIT)) m (.clk(clk), .rst(rst), .req(go && !done), .we(we), .addr(at), .d(d[beat*BUS +: BUS]), .ack(ack), .q(piece));
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin beat <= '0; done <= 1'b0; q <= '0; end
                else begin
                  done <= 1'b0;
                  if (ack) begin
                    q[beat*BUS +: BUS] <= piece;
                    if (beat == BEATS - 1) begin beat <= '0; done <= 1'b1; end
                    else beat <= beat + 1'b1;
                  end
                end
            endmodule
            """);
        Ram(mulk, addk, async);
        var cores = build == 2 ? 2 : 1; var clocks = retired * (8 + beats * (wait + 3)) + 100; string ports = ".clk(clk), .rst(rst), .at(at), .word(word), .halted(halted), .retire(retire), .rpc(rpc), .value(value), .we(we), .rd(rd), .rs(rs), .rt(rt), .ra(ra), .rb(rb), .go(go), .store(store), .addr(addr), .d(d), .done(done), .q(q)", with = ".XLEN(XLEN), .RB(RB), .IMM(IMM), .PW(PW), .IW(IW), .RAMW(RAMW), .ZERO(ZERO)";
        Line($"module t;\n  localparam int XLEN = {xlen}, RB = {rb}, IMM = {imm}, PW = {pw}, IW = {iw}, RAMW = {ramw}, BEATS = {beats}, WAIT = {wait}, ZERO = {zero}, LENGTH = {p.Count}, CORES = {cores}, TRACE = {pcs.Count};"); Bench((int)Math.Min(clocks, 100_000_000));
        Line("  logic [IW-1:0] rom [0:(1<<PW)-1];\n  logic [PW-1:0] pcs [0:TRACE-1];\n  logic [XLEN-1:0] values [0:TRACE-1];\n  logic [XLEN-1:0] last [0:(1<<RB)-1];\n  logic [CORES-1:0] ended = '0;\n  initial for (int i = LENGTH; i < (1 << PW); i++) rom[i] = '0;");
        Fill("rom", iw, [.. p.Select(i => Word(i, rb, imm))]); Fill("pcs", pw, pcs); Fill("values", xlen, values); Fill("last", xlen, r);
        Line($$"""
              genvar g;
              generate
                for (g = 0; g < CORES; g = g + 1) begin : core
                  wire [PW-1:0] at, rpc;
                  wire [IW-1:0] word = rom[at];
                  wire halted, retire, we, go, store, done;
                  wire [XLEN-1:0] value, ra, rb, d, q;
                  wire [RB-1:0] rd, rs, rt;
                  wire [RAMW-1:0] addr;
                  int count = 0;
                  logic [63:0] sum = '0, all = '0;
                  {{(build == 0 ? $"simple #({with}) c ({ports});" : build == 1 ? $"pipeline #({with}) c ({ports});" : $"if (g == 0) begin : one\n        simple #({with}) c ({ports});\n      end else begin : two\n        pipeline #({with}) c ({ports});\n      end")}}
                  registers #(.XLEN(XLEN), .RB(RB)) f (.clk(clk), .rst(rst), .we(we), .rd(rd), .d(value), .rs(rs), .rt(rt), .a(ra), .b(rb));
                  access #(.XLEN(XLEN), .BEATS(BEATS), .RAMW(RAMW), .WAIT(WAIT)) m (.clk(clk), .rst(rst), .go(go), .we(store), .addr(addr), .d(d), .done(done), .q(q));
                  always @(negedge clk) if (!rst && retire && !halted) begin
                    if (count < TRACE) begin
                      check(g * 100000 + count * 10, 64'(rpc), 64'(pcs[count]));
                      check(g * 100000 + count * 10 + 1, 64'(value), 64'(values[count]));
                    end
                    if (g == 0 && count % 16 == 5) $display("%0d %h %h", count, rpc, value);
                    sum = {sum[62:0], sum[63]} ^ 64'(value) ^ (64'(rpc) << 20);
                    count = count + 1;
                  end
                  initial begin
                    wait (halted);
                    @(negedge clk);
                    check(g * 100000 + 90001, 64'(count), 64'd{{retired}});
                    check(g * 100000 + 90002, sum, {{Hex(64, sum)}});
                    for (int i = 0; i < (1 << RB); i++) check(g * 100000 + 91000 + i, 64'(f.r[i]), 64'(last[i]));
                    for (int i = 0; i < (1 << RAMW); i++) begin
                      logic [XLEN-1:0] w;
                      for (int k = 0; k < BEATS; k++) w[k*(XLEN/BEATS) +: XLEN/BEATS] = m.m.mem[i*BEATS+k];
                      all = {all[62:0], all[63]} ^ 64'(w);
                    end
                    check(g * 100000 + 90003, all, {{Hex(64, all)}});
                    ended[g] = 1'b1;
                  end
                end
              endgenerate
              initial begin
                repeat (3) @(negedge clk);
                rst = 0;
                wait (&ended);
                repeat (2) @(negedge clk);
            """);
        Finish(); Line("  end\nendmodule");
    }

    // The instruction set of a design: how many bits the number of an instruction has, and which one each has.
    int opw; List<string> ops = []; HashSet<string> has = []; readonly Dictionary<string, ulong> codes = [];
    void Codes(int bits)
    {
        opw = bits; ops = [.. AllOps.Take(Math.Min(AllOps.Length, 1 << opw))]; has = [.. ops]; HashSet<ulong> taken = [];
        foreach (var op in AllOps) { if (!has.Contains(op)) continue; ulong c; do c = body.Next() & Mask(opw); while (!taken.Add(c)); codes[op] = c; }
    }
    string Code(string op) => Hex(opw, codes[op]);
    ulong Word(Instruction i, int rb, int imm)
        {
            var branch = i.Op is "BEQ" or "BNE" or "BLT"; var low = (ulong)(long)i.Imm; var rd = branch ? low >> imm & Mask(rb) : (ulong)i.Rd;   // a branch has no result, so those bits make its distance longer
            return codes[i.Op] << (3 * rb + imm) | rd << (2 * rb + imm) | (ulong)i.Rs << (rb + imm) | (ulong)i.Rt << imm | low & Mask(imm);
        }

    readonly record struct Outcome(List<ulong> Pcs, List<ulong> Values, List<ulong> Outs, ulong[] R, ulong Sum, ulong All, long Retired);

    /// <summary>The right answers: every instruction in order. all is a sum of the memory at the end.</summary>
    Outcome Execute(List<Instruction> p, int xlen, int regs, int imm, int zero, int pw, ulong[] ram)
    {
        var ramw = Log2(ram.Length);
        var r = new ulong[regs];
        List<ulong> pcs = [], values = [], outs = []; var sum = 0UL; long retired = 0; var full = Mask(xlen); 
        for (var pc = 0; ;)
        {
            var i = p[pc]; ulong a = r[i.Rs], b = r[i.Rt], c = (ulong)(long)i.Imm & full, v = 0; var to = pc + 1; var sh = (int)(b & (ulong)((1 << Log2(xlen)) - 1)); long sa = Signed(a, xlen), sb = Signed(b, xlen); var writes = true; var at = (int)((a + c) & full & (ulong)((1 << ramw) - 1));
            switch (i.Op)
            {
                case "ADD": v = a + b; break; case "SUB": v = a - b; break; case "AND": v = a & b; break; case "OR": v = a | b; break; case "XOR": v = a ^ b; break; case "MUL": v = a * b; break;
                case "SLL": v = sh >= xlen ? 0 : a << sh; break; case "SRL": v = sh >= xlen ? 0 : a >> sh; break; case "SRA": v = (ulong)(sa >> Math.Min(sh, 63)); break;
                case "SLT": v = sa < sb ? 1UL : 0; break; case "SLTU": v = a < b ? 1UL : 0; break; case "ADDI": v = a + c; break; case "XORI": v = a ^ c; break; case "SHI": v = (imm >= xlen ? 0 : a << imm) | (ulong)i.Imm & Mask(imm); break;
                case "LD": v = ram[at]; break; case "ST": v = b; ram[at] = b; writes = false; break; case "OUT": v = a; writes = false; outs.Add(a & full); break;
                case "BEQ": writes = false; if (a == b) to = pc + i.Imm; break; case "BNE": writes = false; if (a != b) to = pc + i.Imm; break; case "BLT": writes = false; if (sa < sb) to = pc + i.Imm; break;
                case "JAL": v = (ulong)pc + 1; to = pc + i.Imm; break; case "JR": writes = false; to = (int)(a & Mask(pw)); break; case "HALT": writes = false; break;
            }
            v &= full; if (writes && (zero == 0 || i.Rd != 0)) r[i.Rd] = v;
            retired++; if (pcs.Count < 256) { pcs.Add((ulong)pc); values.Add(v); }
            sum = (sum << 1 | sum >> 63) ^ v ^ (ulong)pc << 20;
            if (i.Op == "HALT") break;
            pc = to; if (retired > 200_000 || pc >= p.Count) throw new InvalidOperationException($"the program of seed {seed} never ends");
        }
        var all = 0UL; foreach (var w in ram) all = (all << 1 | all >> 63) ^ w;
        return new(pcs, values, outs, r, sum, all, retired);
    }

    /// <summary>The instruction codes, the arithmetic and the registers.</summary>
    void Parts(int async)
    {
        string Sum(string op, string text) => has.Contains(op) ? $"\n      {op}: y = {text};" : "";
        Line($"package isa;\n  localparam int OPW = {opw};\n{string.Join("\n", ops.Select(x => $"  localparam logic [OPW-1:0] {x} = {Code(x)};"))}\nendpackage");
        Line($$"""
            module alu import isa::*; #(parameter int XLEN = 32, parameter int IMM = 8, parameter int PW = 8)
              (input logic [OPW-1:0] op, input logic [XLEN-1:0] a, input logic [XLEN-1:0] b, input logic [IMM-1:0] imm, input logic [PW-1:0] pc, output logic [XLEN-1:0] y);
              wire [$clog2(XLEN)-1:0] by = b[$clog2(XLEN)-1:0];
              wire signed [XLEN-1:0] sa = a, sb = b;
              wire [XLEN-1:0] c = XLEN'($signed(imm));
              {{body.Pick("always_comb", "always @*")}}
                case (op){{Sum("ADD", "a + b")}}{{Sum("SUB", "a - b")}}{{Sum("AND", "a & b")}}{{Sum("OR", "a | b")}}{{Sum("XOR", "a ^ b")}}{{Sum("SLL", "a << by")}}{{Sum("SRL", "a >> by")}}{{Sum("SRA", "sa >>> by")}}{{Sum("SLT", "XLEN'(sa < sb)")}}{{Sum("SLTU", "XLEN'(a < b)")}}{{Sum("MUL", "a * b")}}
                  ADDI: y = a + c;{{Sum("XORI", "a ^ c")}}
                  SHI: y = (a << IMM) | XLEN'(imm);
                  ST: y = b;
                  OUT: y = a;
                  JAL: y = XLEN'(pc) + 1'b1;
                  default: y = '0;
                endcase
            endmodule
            module registers #(parameter int XLEN = 32, parameter int RB = 3)
              (input logic clk, input logic rst, input logic we, input logic [RB-1:0] rd, input logic [XLEN-1:0] d, input logic [RB-1:0] rs, input logic [RB-1:0] rt, output logic [XLEN-1:0] a, output logic [XLEN-1:0] b);
              logic [XLEN-1:0] r [0:(1<<RB)-1];
              {{Ff()}} @({{Edge(async)}})
                if (rst) for (int i = 0; i < (1 << RB); i++) r[i] <= '0;
                else if (we) r[rd] <= d;
              assign a = we && rd == rs ? d : r[rs];
              assign b = we && rd == rt ? d : r[rt];
            endmodule
            """);
    }

    const string Ports = "(input logic clk, input logic rst, output logic [PW-1:0] at, input logic [IW-1:0] word, output logic halted, output logic retire, output logic [PW-1:0] rpc, output logic [XLEN-1:0] value,\n  output logic we, output logic [RB-1:0] rd, output logic [RB-1:0] rs, output logic [RB-1:0] rt, input logic [XLEN-1:0] ra, input logic [XLEN-1:0] rb,\n  output logic go, output logic store, output logic [RAMW-1:0] addr, output logic [XLEN-1:0] d, input logic done, input logic [XLEN-1:0] q)";
    const string Sizes = "#(parameter int XLEN = 32, parameter int RB = 3, parameter int IMM = 8, parameter int PW = 8, parameter int IW = 32, parameter int RAMW = 4, parameter int ZERO = 0)";
    string Taken(string op, string a, string b, string at) => $"({op} == BEQ && {a} == {b}) || ({op} == BNE && {a} != {b}) || {op} == JAL{(has.Contains("BLT") ? $" || ({op} == BLT && $signed({a}) < $signed({b}))" : "")}{(has.Contains("JR") ? $" || {op} == JR" : "")}";
    string Target(string op, string a, string pc, string far, string imm) => $"{(has.Contains("JR") ? $"{op} == JR ? PW'({a}) : " : "")}{op} == JAL ? {pc} + PW'($signed({imm})) : {pc} + PW'($signed({far}))";
    string Writes(string op) => $"!({op} == ST || {op} == OUT || {op} == BEQ || {op} == BNE || {op} == HALT{(has.Contains("BLT") ? $" || {op} == BLT" : "")}{(has.Contains("JR") ? $" || {op} == JR" : "")})";

    void Simple(int async)
    {
        Line($$"""
            // One instruction at a time, in up to five steps.
            module simple import isa::*; {{Sizes}}
              {{Ports}};
              typedef enum logic [2:0] {FETCH, READ, EXEC, MEMORY, BACK} state_t;
              state_t s;
              logic [PW-1:0] pc;
              logic [IW-1:0] ir;
              logic [XLEN-1:0] a, b, result;
              logic jump;
              wire [OPW-1:0] op;
              wire [RB-1:0] to;
              wire [IMM-1:0] imm;
              wire [XLEN-1:0] y;
              assign {op, to, rs, rt, imm} = ir;
              assign at = pc;
              assign rd = to;
              assign we = s == BACK && {{Writes("op")}} && !(ZERO != 0 && to == 0);
              assign value = op == LD ? q : result;
              assign retire = s == BACK;
              assign rpc = pc;
              assign go = s == MEMORY;
              assign store = op == ST;
              wire [XLEN-1:0] near = a + XLEN'($signed(imm));   // on its own, because Icarus 12 makes the sum as wide as the address
              assign addr = RAMW'(near);
              assign d = b;
              alu #(.XLEN(XLEN), .IMM(IMM), .PW(PW)) u (.op(op), .a(a), .b(b), .imm(imm), .pc(pc), .y(y));
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin s <= FETCH; pc <= '0; ir <= '0; a <= '0; b <= '0; result <= '0; jump <= 1'b0; halted <= 1'b0; end
                else case (s)
                  FETCH: if (!halted) begin ir <= word; s <= READ; end
                  READ: begin a <= ra; b <= rb; s <= EXEC; end
                  EXEC: begin result <= y; jump <= {{Taken("op", "a", "b", "pc")}}; s <= op == LD || op == ST ? MEMORY : BACK; end
                  MEMORY: if (done) s <= BACK;
                  BACK: begin
                    pc <= jump ? {{Target("op", "a", "pc", "{to, imm}", "imm")}} : pc + 1'b1;
                    if (op == HALT) halted <= 1'b1;
                    s <= FETCH;
                  end
                  default: s <= FETCH;
                endcase
            endmodule
            """);
    }

    void Pipeline(int async)
    {
        Line($$"""
            // Five instructions at the same time. Results go straight to the instructions behind them, a load delays its user by one clock,
            // a jump throws away two instructions, and all wait for the memory.
            module pipeline import isa::*; {{Sizes}}
              {{Ports}};
              logic [PW-1:0] pc, dpc, xpc, mpc, wpc;
              logic dv, xv, mv, wv, xw, mw, ww;
              logic [IW-1:0] dir;
              logic [OPW-1:0] xop, mop, wop;
              logic [RB-1:0] xrd, mrd, wrd, xrs, xrt;
              logic [IMM-1:0] ximm;
              logic [XLEN-1:0] xa, xb, my, md, wy;
              logic [RAMW-1:0] maddr;
              wire [OPW-1:0] dop;
              wire [RB-1:0] drd;
              wire [IMM-1:0] dimm;
              wire [XLEN-1:0] y;
              logic [XLEN-1:0] a, b;
              assign {dop, drd, rs, rt, dimm} = dir;
              wire memory = mv && (mop == LD || mop == ST);
              wire freeze = (memory && !done) || halted;
              wire hold = dv && xv && xw && xop == LD && (xrd == rs || xrd == rt);
              wire [XLEN-1:0] near = a + XLEN'($signed(ximm));
              wire jump = xv && ({{Taken("xop", "a", "b", "xpc")}} || xop == HALT);
              wire [PW-1:0] target = xop == HALT ? xpc : {{Target("xop", "a", "xpc", "{xrd, ximm}", "ximm")}};
              {{body.Pick("always_comb", "always @*")}} begin
                a = xa;
                b = xb;
                if (wv && ww && wrd == xrs) a = wy;
                if (wv && ww && wrd == xrt) b = wy;
                if (mv && mw && mop != LD && mrd == xrs) a = my;
                if (mv && mw && mop != LD && mrd == xrt) b = my;
              end
              alu #(.XLEN(XLEN), .IMM(IMM), .PW(PW)) u (.op(xop), .a(a), .b(b), .imm(ximm), .pc(xpc), .y(y));
              assign at = pc;
              assign go = memory;
              assign store = mop == ST;
              assign addr = maddr;
              assign d = md;
              assign we = wv && ww;
              assign rd = wrd;
              assign value = wy;
              assign rpc = wpc;
              assign retire = wv && !freeze;
              {{Ff()}} @({{Edge(async)}})
                if (rst) begin
                  pc <= '0; {dv, xv, mv, wv, xw, mw, ww} <= '0; halted <= 1'b0; dir <= '0; dpc <= '0; xpc <= '0; mpc <= '0; wpc <= '0; xop <= '0; mop <= '0; wop <= '0;
                  xrd <= '0; mrd <= '0; wrd <= '0; xrs <= '0; xrt <= '0; ximm <= '0; xa <= '0; xb <= '0; my <= '0; md <= '0; wy <= '0; maddr <= '0;
                end else if (!freeze) begin
                  if (jump) begin pc <= target; dv <= 1'b0; end
                  else if (!hold) begin pc <= pc + 1'b1; dv <= 1'b1; dir <= word; dpc <= pc; end
                  xv <= dv && !hold && !jump;
                  xop <= dop; xrd <= drd; xrs <= rs; xrt <= rt; ximm <= dimm; xpc <= dpc; xa <= ra; xb <= rb;
                  xw <= {{Writes("dop")}} && !(ZERO != 0 && drd == 0);
                  mv <= xv; mop <= xop; mw <= xw; mrd <= xrd; my <= y; md <= b; mpc <= xpc; maddr <= RAMW'(near);
                  wv <= mv; wop <= mop; ww <= mw; wrd <= mrd; wpc <= mpc; wy <= mop == LD ? q : my;
                  if (wv && wop == HALT) halted <= 1'b1;
                end
            endmodule
            """);
    }
}
