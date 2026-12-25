// 64 gated clocks with 32 registers each, one is on
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  wire [31:0] y [0:63];
  for (genvar i = 0; i < 64; i++) begin : g logic en; wire gc = clk & en; always_latch if (!clk) en = cyc[5:0] == 6'(i);
    logic [31:0] v [0:31]; always_ff @(posedge gc) begin v[0] <= r; for (int k = 1; k < 32; k++) v[k] <= v[k-1] + r; end assign y[i] = v[31]; end
  always_ff @(posedge clk) s <= s ^ y[r[5:0]];
endmodule
