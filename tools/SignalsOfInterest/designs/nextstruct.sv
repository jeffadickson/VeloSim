// The next state of a 2,048 bit struct is a copy with one field changed
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  typedef struct packed { logic [63:0][31:0] f; } st; st q = 0, d;
  always_comb begin d = q; d.f[r[5:0]] = r; end
  always_ff @(posedge clk) begin q <= d; s <= s ^ q.f[r[13:8]]; end
endmodule
