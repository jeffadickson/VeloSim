namespace RandomDesigns;

/// <summary>
/// Hardware that checks itself without a testbench, for a GPU: no delays, no waits, and everything random comes from the input seed. Thousands of copies
/// run at the same time (GpuRuns). The module is `gpu`; `fail` stays on after a wrong answer, `done` after the first complete test, and `checks` counts.
/// </summary>
public sealed partial class Hardware
{
    public static readonly string[] GpuKinds = ["cpu"];
    bool gpu;

    /// <summary>The design of a seed, kind and sizes with the module gpu instead of a testbench. Its first line is that of the usual design.</summary>
    public static string MakeGpu(long seed, string what)
    {
        var p = what.Split(':'); if (p.Length < 2 || !GpuKinds.Contains(p[1])) throw new Failed($"for a GPU there is only {string.Join(", ", GpuKinds.Select(k => $"hardware:{k}"))}");
        var h = Of(seed, what); h.gpu = true; return h.Text();
    }

    /// <summary>
    /// The processor that takes one instruction at a time beside the one with a pipeline. Both run the same random instructions from a random memory, and
    /// each instruction must have the same place and result in both. A test ends after 64 instructions, at HALT, or as a failure when a processor hangs.
    /// </summary>
    void CpuOnGpu(int xlen, int rb, int imm, int ramw, int wait, int zero, int async)
    {
        int pw = 7, iw = opw + 3 * rb + imm; var near = Math.Min(rb, 2);
        string Core(string name, int n) => $$"""
              wire [PW-1:0] at{{n}}, rpc{{n}};
              wire halted{{n}}, retire{{n}}, we{{n}}, go{{n}}, store{{n}}, done{{n}};
              wire [XLEN-1:0] value{{n}}, ra{{n}}, rb{{n}}, d{{n}}, q{{n}};
              wire [RB-1:0] rd{{n}}, rs{{n}}, rt{{n}};
              wire [RAMW-1:0] addr{{n}};
              wire [IW-1:0] word{{n}} = instruction(key, at{{n}});
              {{name}} #(.XLEN(XLEN), .RB(RB), .IMM(IMM), .PW(PW), .IW(IW), .RAMW(RAMW), .ZERO({{zero}})) c{{n}} (.clk(clk), .rst(start), .at(at{{n}}), .word(word{{n}}), .halted(halted{{n}}), .retire(retire{{n}}), .rpc(rpc{{n}}), .value(value{{n}}),
                .we(we{{n}}), .rd(rd{{n}}), .rs(rs{{n}}), .rt(rt{{n}}), .ra(ra{{n}}), .rb(rb{{n}}), .go(go{{n}}), .store(store{{n}}), .addr(addr{{n}}), .d(d{{n}}), .done(done{{n}}), .q(q{{n}}));
              registers #(.XLEN(XLEN), .RB(RB)) f{{n}} (.clk(clk), .rst(start), .we(we{{n}}), .rd(rd{{n}}), .d(value{{n}}), .rs(rs{{n}}), .rt(rt{{n}}), .a(ra{{n}}), .b(rb{{n}}));
              store #(.XLEN(XLEN), .RAMW(RAMW), .WAIT({{wait}})) m{{n}} (.clk(clk), .rst(start), .key(key), .go(go{{n}}), .we(store{{n}}), .addr(addr{{n}}), .d(d{{n}}), .done(done{{n}}), .q(q{{n}}));
              logic [6:0] count{{n}};
              logic [PW-1:0] pcs{{n}} [0:63];
              logic [XLEN-1:0] values{{n}} [0:63];
              wire takes{{n}} = !start && retire{{n}} && !halted{{n}} && count{{n}} != 7'd64;
              always_ff @(posedge clk) if (start) count{{n}} <= '0; else if (takes{{n}}) count{{n}} <= count{{n}} + 1'b1;
              always_ff @(posedge clk) if (takes{{n}}) begin pcs{{n}}[count{{n}}[5:0]] <= rpc{{n}}; values{{n}}[count{{n}}[5:0]] <= value{{n}}; end
            """;
        var usual = ops.Where(o => o != "HALT").ToList();
        Line($$"""
            package dice;
              function automatic logic [31:0] mix(input logic [31:0] x);
                logic [31:0] y;
                y = x ^ (x >> 16); y = y * 32'h7feb352d;
                y = y ^ (y >> 15); y = y * 32'h846ca68b;
                return y ^ (y >> 16);
              endfunction
            endpackage
            // A memory that is random again after each reset. go stays until done, which is on for one clock, and q stays behind it.
            module store import dice::*; #(parameter int XLEN = 32, parameter int RAMW = 4, parameter int WAIT = 0)
              (input logic clk, input logic rst, input logic [31:0] key, input logic go, input logic we, input logic [RAMW-1:0] addr, input logic [XLEN-1:0] d, output logic done, output logic [XLEN-1:0] q);
              logic [XLEN-1:0] mem [0:(1<<RAMW)-1];
              logic [(1<<RAMW)-1:0] written;
              logic [2:0] slow;
              wire [31:0] low = mix(key ^ (32'(addr) + 32'h51)), high = mix(low + 32'h3c6ef372);
              wire now = go && !done && slow == WAIT;
              always_ff @(posedge clk)
                if (rst) begin done <= 1'b0; slow <= '0; written <= '0; q <= '0; end
                else begin
                  done <= now;
                  slow <= go && !done && !now ? slow + 1'b1 : '0;
                  if (now) q <= written[addr] ? mem[addr] : XLEN'({high, low});
                  if (now && we) written[addr] <= 1'b1;
                end
              always_ff @(posedge clk) if (now && we) mem[addr] <= d;
            endmodule
            module gpu import isa::*; import dice::*; (input logic clk, input logic rst, input logic [31:0] seed, output logic fail, output logic done, output logic [31:0] checks, output logic [31:0] tests);
              localparam int XLEN = {{xlen}}, RB = {{rb}}, IMM = {{imm}}, PW = {{pw}}, IW = {{iw}}, RAMW = {{ramw}}, LIMIT = {{64 * (10 + wait) + 40}};
              localparam logic [OPW-1:0] USUAL [0:{{usual.Count - 1}}] = '{{{string.Join(", ", usual)}}};
              // Every address has an instruction. Half of them use few registers, so that results are needed at once.
              function automatic logic [IW-1:0] instruction(input logic [31:0] of, input logic [PW-1:0] at);
                logic [31:0] a, b;
                logic [RB-1:0] x, y, z;
                logic [OPW-1:0] op;
                a = mix(of + 32'(at) * 32'h9e3779b9);
                b = mix(a ^ 32'h2545f491);
                op = a[5:0] == 6'd0 ? HALT : USUAL[a[13:6] % 8'd{{usual.Count}}];
                x = RB'(b[31:27]); y = RB'(b[26:22]); z = RB'(b[21:17]);
                if (a[14]) begin x = RB'(b[{{26 + near}}:27]); y = RB'(b[{{21 + near}}:22]); z = RB'(b[{{16 + near}}:17]); end
                return {op, x, y, z, IMM'(a[31:15] >> (a[14] ? 32'd0 : 32'd{{Math.Max(0, 17 - imm)}}))};
              endfunction
              logic start;
              logic [31:0] key;
              logic [11:0] clocks;
            {{Core("simple", 0)}}
            {{Core("pipeline", 1)}}
              logic [6:0] seen;
              wire both = seen < count0 && seen < count1;
              wire [5:0] n = seen[5:0];
              wire wrong = both && (pcs0[n] != pcs1[n] || values0[n] != values1[n]);
              wire ended = halted0 && halted1 && !both;
              wire late = clocks == 12'(LIMIT);
              always_ff @(posedge clk)
                if (rst) begin start <= 1'b1; key <= mix(seed); clocks <= '0; seen <= '0; fail <= 1'b0; done <= 1'b0; checks <= '0; tests <= '0; end
                else if (start) begin start <= 1'b0; clocks <= '0; seen <= '0; end
                else begin
                  clocks <= clocks + 1'b1;
                  if (both) begin seen <= seen + 1'b1; checks <= checks + 1'b1; end
                  if (wrong || (ended && count0 != count1) || late) fail <= 1'b1;
                  if (seen == 7'd64 || ended || late) begin start <= 1'b1; key <= mix(key + 32'h6a09e667); done <= 1'b1; tests <= tests + 1'b1; end
                end
            endmodule
            """);
    }
}
