// The next state of a 256 word array is a copy with one word changed
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [0:255], d [0:255]; initial foreach (q[i]) q[i] = i;
  always_comb begin d = q; d[r[7:0]] = r; end
  always_ff @(posedge clk) begin q <= d; s <= s ^ q[r[15:8]]; end
endmodule
