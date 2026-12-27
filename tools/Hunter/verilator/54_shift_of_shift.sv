// `(a << s) << r` becomes `a << (s + r)`, and the sum is cut to the bits of `s` and `r`: twice 31 moves by 30 instead of 62.
// In Verilator 5.050: wrong result with optimization, right with -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module m(input logic [64:0] a, input logic [4:0] s, r, output logic [64:0] x, y, output logic [31:0] z);
  assign x = (a << s) << r;
  assign y = (a >> s) >> r;
  assign z = (a[31:0] << s) << r;
endmodule
module t;
  logic [64:0] a = 65'h1_2345_6789_abcd_ef01, x, y; logic [4:0] s = 31, r = 31; logic [31:0] z;
  m u(a, s, r, x, y, z);
  initial begin #1 `C(x, 65'h4000000000000000) `C(y, 65'h4) `C(z, 32'h0) end
endmodule
