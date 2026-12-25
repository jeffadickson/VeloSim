// Copies of clocks and data share storage also where a design forces signals or calls C code.
module stage(input logic clk_i, input logic rst_ni, input logic [7:0] d, output logic [7:0] q);
  always_ff @(posedge clk_i or negedge rst_ni) if (!rst_ni) q <= 0; else q <= d + 8'd1;
endmodule
module chain(input logic clk_i, input logic rst_ni, input logic [7:0] d, output logic [7:0] q);
  logic [7:0] m; stage a(.clk_i, .rst_ni, .d, .q(m)); stage b(.clk_i, .rst_ni, .d(m), .q);
endmodule
module t;
  import "DPI-C" function int abs(input int x);
  logic clk = 0, rst_n = 0; logic [7:0] d = 0, q1, q2; int cyc = 0;
  chain u(.clk_i(clk), .rst_ni(rst_n), .d, .q(q1)); chain v(.clk_i(clk), .rst_ni(rst_n), .d(q1), .q(q2));
  initial begin
    repeat (30) begin
      #5 clk = 1; #5 clk = 0; cyc++; d = d + 8'(abs(-3)); if (cyc == 2) rst_n = 1;
      case (cyc)
        5: force u.a.clk_i = 1'b0;        // Only the innermost clock stops
        8: release u.a.clk_i;
        10: force v.clk_i = 1'b1;         // A whole branch
        13: release v.clk_i;
        15: force u.rst_ni = 1'b0;
        17: release u.rst_ni;
        18: force v.b.d = 8'h40;
        20: release v.b.d;
        21: force clk = 1'b1;             // The source
        22: release clk;
        23: force u.b.d = v.a.q;          // Follows a register through a copy
        27: release u.b.d;
        default: ;
      endcase
      #1 $display("%0d %h %h %h %h %b%b%b%b %b%b %h %h", cyc, u.a.q, q1, v.a.q, q2, clk, u.clk_i, u.a.clk_i, v.b.clk_i, u.a.rst_ni, v.a.rst_ni, u.b.d, v.b.d);
    end
    $finish;
  end
endmodule
