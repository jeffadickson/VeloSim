// A memory of 256 bit words with 32 byte enables, one is on
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [255:0] m [0:255]; logic [31:0] be; initial foreach (m[i]) m[i] = 0; assign be = 32'b1 << r[4:0];
  always_ff @(posedge clk) begin for (int i = 0; i < 32; i++) if (be[i]) m[r[12:5]][i*8 +: 8] <= r[31:24]; s <= s ^ m[r[20:13]][31:0]; end
endmodule
