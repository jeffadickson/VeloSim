// 256 processes on @(posedge flag[i]), one flag changes
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [255:0] f = 0; logic [31:0] c [0:255];
  initial foreach (c[i]) c[i] = 0;
  always_ff @(posedge clk) f[r[7:0]] <= ~f[r[7:0]];
  for (genvar i = 0; i < 256; i++) always @(posedge f[i]) c[i] <= c[i] + 1;
  always_ff @(posedge clk) s <= s ^ c[r[15:8]];
endmodule
