// A covergroup of 16 points is sampled on every clock, values rarely change
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [3:0] v = 0; always_ff @(posedge clk) begin if (cyc[7:0] == 0) v <= r[3:0]; s <= s ^ 32'(v); end
  covergroup cg @(posedge clk); a: coverpoint v; b: coverpoint r[0]; x: cross a, b; endgroup
  cg c [16]; initial foreach (c[i]) c[i] = new;
endmodule
