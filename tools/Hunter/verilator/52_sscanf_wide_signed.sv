// `$sscanf` with %d doesn't extend the sign of a negative number in a variable of more than 64 bits.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic signed [79:0] a; logic signed [63:0] b; int n;
  initial begin
    n = $sscanf("-2", "%d", a); `C(a, -80'sd2) `C(n, 1)
    n = $sscanf("-2", "%d", b); `C(b, -64'sd2)
  end
endmodule
