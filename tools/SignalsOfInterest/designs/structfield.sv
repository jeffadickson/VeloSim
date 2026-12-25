// Logic reads one field each of a 2,048 bit struct, one field changes per cycle
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  typedef struct packed { logic [31:0] [63:0] f; } st;
  st a; logic [31:0] y [0:63];
  always_ff @(posedge clk) a[(r[5:0])*32 +: 32] <= r;
  for (genvar i = 0; i < 64; i++) assign y[i] = a[i*32 +: 32] * 32'd77 + i;
  always_ff @(posedge clk) s <= s ^ y[cyc[5:0]];
endmodule
