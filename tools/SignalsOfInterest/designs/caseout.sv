// One block with 64 outputs from separate inputs, one input changes
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [0:63]; logic [31:0] y [0:63];
  always_ff @(posedge clk) q[r[5:0]] <= r;
  always_comb for (int i = 0; i < 64; i++) begin y[i] = q[i] * 32'd77; if (q[i][0]) y[i] = y[i] ^ (y[i] >> 5); else y[i] = y[i] + (y[i] >> 7); end
  always_ff @(posedge clk) s <= s ^ y[r[11:6]];
endmodule
