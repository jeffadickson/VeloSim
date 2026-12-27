// `find`, `find_first` and `find_last` go through an array with a descending range from its lowest index, not from the left.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  int a[2:0] = '{3, 2, 1}, b[0:2] = '{3, 2, 1}, q[$];
  initial begin
    q = a.find_first with (item > 0); `C(q[0], 3)
    q = a.find_last with (item > 0);  `C(q[0], 1)
    q = a.find with (item > 1);       `C(q[0], 3)
    q = b.find_first with (item > 0); `C(q[0], 3)
  end
endmodule
