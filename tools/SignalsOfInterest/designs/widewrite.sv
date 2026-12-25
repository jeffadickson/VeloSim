// One byte of a 4,096 bit register is written per cycle, one byte is read
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [4095:0] w = 0;
  always_ff @(posedge clk) begin w[{r[8:0], 3'b0} +: 8] <= r[31:24]; s <= {s[23:0], s[31:24]} ^ 32'(w[{cyc[8:0], 3'b0} +: 8]); end
endmodule
