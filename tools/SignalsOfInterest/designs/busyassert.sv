// 128 assertions over two cycles whose condition is met half of the time
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [127:0] go = 0, ok = 0;
  always_ff @(posedge clk) begin go <= {4{r}}; ok <= go; s <= s ^ ok[31:0]; end
  for (genvar i = 0; i < 128; i++) assert property (@(posedge clk) go[i] |-> ##1 ok[i]);
endmodule
