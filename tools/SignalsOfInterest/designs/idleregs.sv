// 2,048 registers with an enable that is off in 15 of 16 cycles
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] q [0:2047]; wire [31:0] y [0:2047];
  for (genvar i = 0; i < 2048; i++) begin : g logic [31:0] v = 0; always_ff @(posedge clk) if (cyc[3:0] == 4'(i)) v <= r + i; assign y[i] = v ^ (v >> 3); end
  always_ff @(posedge clk) s <= s ^ y[r[10:0]];
endmodule
