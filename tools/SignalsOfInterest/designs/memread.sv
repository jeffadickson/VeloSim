// Eight read ports of a 4,096 word memory, a write to another word each cycle
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] m [0:4095]; logic [31:0] y [0:7]; logic [11:0] a [0:7];
  initial begin foreach (m[i]) m[i] = i; foreach (a[i]) a[i] = 12'(i * 5); end
  always_ff @(posedge clk) begin m[{1'b1, r[10:0]}] <= r; if (cyc[4:0] == 0) a[r[2:0]] <= {1'b0, r[20:10]}; end
  for (genvar i = 0; i < 8; i++) always_comb begin y[i] = m[a[i]]; for (int k = 0; k < 20; k++) y[i] = {y[i][30:0], y[i][31]} + y[i]; end
  always_ff @(posedge clk) s <= s ^ y[cyc[2:0]];
endmodule
