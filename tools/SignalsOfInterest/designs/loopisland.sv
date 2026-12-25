// One settle loop of two wires beside 512 independent wires
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  wire [31:0] y [0:511]; logic [31:0] q [0:511]; logic [3:0] a, b;
  always_comb a = r[0] ? b : r[4:1]; always_comb b = r[0] ? r[8:5] : a;
  for (genvar i = 0; i < 512; i++) begin always_ff @(posedge clk) if (r[8:0] == 9'(i)) q[i] <= r; assign y[i] = q[i] * 32'd77 + 32'(a); end
  always_ff @(posedge clk) s <= s ^ y[r[17:9]] ^ 32'(b);
endmodule
