// A function returns a struct of 32 words and one is used
module t;
  logic clk = 0; int n, cyc = 0; logic [31:0] r = 32'hdeadbeef, s = 0;
  initial if (!$value$plusargs("n=%d", n)) n = 1000;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin cyc <= cyc + 1; r <= {r[30:0], r[31]^r[21]^r[1]^r[0]}; if (cyc == n) begin $display("%h", s); $finish; end end
  typedef struct { logic [31:0] f [0:31]; } st;
  function automatic st mk(input logic [31:0] x); st o; for (int i = 0; i < 32; i++) o.f[i] = x * i; return o; endfunction
  st v; always_comb v = mk(r); always_ff @(posedge clk) s <= s ^ v.f[r[4:0]];
endmodule
