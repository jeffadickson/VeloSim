// A task with a ref and an inout array of 256 words changes one word
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  logic [31:0] a [0:255], b [0:255]; initial foreach (a[i]) begin a[i] = i; b[i] = i; end
  task automatic one(ref logic [31:0] x [0:255], inout logic [31:0] y [0:255], input logic [7:0] i); x[i] = r; y[i] ^= r; endtask
  always @(posedge clk) begin one(a, b, r[7:0]); s <= s ^ b[r[15:8]] ^ a[r[23:16]]; end
endmodule
