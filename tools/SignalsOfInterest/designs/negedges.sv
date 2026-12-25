// 64 processes on the other clock edge, nothing to do on this one
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] y [0:63]; for (genvar i = 0; i < 64; i++) always_ff @(negedge clk) if (r[5:0] == 6'(i)) y[i] <= r;
  always_ff @(posedge clk) s <= s ^ y[r[11:6]];
endmodule
