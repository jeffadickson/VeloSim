// A clocking block samples 64 signals, one is read
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [0:63];
  for (genvar i = 0; i < 64; i++) begin : g logic [31:0] v; always_ff @(posedge clk) if (r[5:0] == 6'(i)) v <= r; clocking cb @(posedge clk); input v; endclocking end
  always_ff @(posedge clk) s <= s ^ g[3].cb.v;
endmodule
