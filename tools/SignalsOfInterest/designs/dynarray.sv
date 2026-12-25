// A dynamic array of 1,024 words is read and written at one place
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q []; initial begin q = new[1024]; foreach (q[i]) q[i] = i; end
  always @(posedge clk) begin q[r[9:0]] = r; s <= s ^ q[r[19:10]]; end
endmodule
