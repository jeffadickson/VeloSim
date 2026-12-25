// $monitor of 32 words that never change
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [0:31]; initial begin foreach (q[i]) q[i] = i; $monitor("%h %h %h %h", q[0], q[1], q[2], q[3]); end
  always_ff @(posedge clk) begin if (n == 5) q[0] <= r; s <= s ^ r; end
endmodule
