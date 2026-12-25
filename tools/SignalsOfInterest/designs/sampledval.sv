// $rose and $stable on 256 bits, few change
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [255:0] v = 0; logic [7:0] k; logic [255:0] e;
  always_ff @(posedge clk) begin v[r[7:0]] <= ~v[r[7:0]]; s <= s + 32'(e[r[15:8]]); end
  for (genvar i = 0; i < 256; i++) always_ff @(posedge clk) e[i] <= $rose(v[i]);
endmodule
