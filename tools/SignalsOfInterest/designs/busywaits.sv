// 64 processes wait for the clock and then for 10 cycles
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] c [0:63]; initial foreach (c[i]) c[i] = 0;
  for (genvar i = 0; i < 64; i++) initial forever begin repeat (10) @(posedge clk); c[i] = c[i] + r; end
  always_ff @(posedge clk) s <= s ^ c[r[5:0]];
endmodule
