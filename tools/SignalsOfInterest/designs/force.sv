// One of 1,024 registers is forced once
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  wire [31:0] y [0:1023];
  for (genvar i = 0; i < 1024; i++) begin : g logic [31:0] v; always_ff @(posedge clk) if (r[9:0] == 10'(i)) v <= r; assign y[i] = v * 32'd77; end
  initial begin repeat (10) @(posedge clk); force g[5].v = 32'h55; repeat (10) @(posedge clk); release g[5].v; end
  always_ff @(posedge clk) s <= s ^ y[r[19:10]];
endmodule
