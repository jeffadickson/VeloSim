// $past of 64 registers of 256 bits, eight cycles back, one is read
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [255:0] w [0:63]; logic [255:0] p [0:63];
  for (genvar i = 0; i < 64; i++) always_ff @(posedge clk) begin if (r[5:0] == 6'(i)) w[i] <= {8{r}}; p[i] <= $past(w[i], 8); end
  always_ff @(posedge clk) s <= s ^ p[r[11:6]][31:0];
endmodule
