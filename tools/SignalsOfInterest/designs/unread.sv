// 512 wide products that nothing reads
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  wire [63:0] y [0:511]; logic [31:0] q [0:511];
  for (genvar i = 0; i < 512; i++) begin always_ff @(posedge clk) q[i] <= r + i; wire [63:0] z = q[i] * 64'd77777; assign y[i] = z; end
  always_ff @(posedge clk) s <= s ^ q[5];
endmodule
