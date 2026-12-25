// One bit is read from each of 64 products of 128 bits
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [127:0] q [0:63]; wire [63:0] b;
  for (genvar i = 0; i < 64; i++) begin always_ff @(posedge clk) q[i] <= {4{r}} + i; wire [127:0] z = (q[i] + {4{r}}) ^ (q[i] - 128'(r)); assign b[i] = z[7]; end
  always_ff @(posedge clk) s <= s ^ b[31:0] ^ b[63:32];
endmodule
