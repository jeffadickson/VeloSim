// 32 interfaces with 8 signals each through modports, one is used
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  bus b [32] (); logic [31:0] y [0:31]; for (genvar i = 0; i < 32; i++) begin always_ff @(posedge clk) if (r[4:0] == 5'(i)) b[i].d <= r; dev u(b[i], y[i]); end
  always_ff @(posedge clk) s <= s ^ y[r[9:5]];
endmodule
interface bus; logic [31:0] d, a, x, z; assign a = d + 1; assign x = a ^ d; assign z = x + a; endinterface
module dev(bus b, output logic [31:0] y); assign y = b.z ^ b.a;
endmodule
