// Clock from one bit of a 512 bit vector that changes in other bits
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [511:0] v = 0; logic [31:0] c = 0;
  always_ff @(posedge clk) begin v[r[8:0]] <= ~v[r[8:0]]; s <= s ^ c; end
  always @(posedge v[7]) c <= c + r;
endmodule
