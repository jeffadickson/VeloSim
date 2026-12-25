// A delay line of 256 words written as a loop
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [0:255];
  always_ff @(posedge clk) begin q[0] <= r; for (int i = 1; i < 256; i++) q[i] <= q[i-1]; s <= s ^ q[255]; end
endmodule
