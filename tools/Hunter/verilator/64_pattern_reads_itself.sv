// `a = '{a[2], a[0], a[1]}` reads elements that the same assignment has already changed.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  int a [3] = '{1, 2, 3};
  initial begin #1 a = '{a[2], a[0], a[1]}; `C(a[0], 3) `C(a[1], 1) `C(a[2], 2) end
endmodule
