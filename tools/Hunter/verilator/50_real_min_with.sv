// `min` and `max` with a real expression round the elements first, so they may return another one.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  real q[$], m[$]; int n;
  initial begin
    q = '{1.25, -1.0}; m = q.min with (item * item); n = int'(m[0] * 4); `C(n, -4)
    q = '{0.25, 0.5, -0.75}; m = q.max with (item * item); n = int'(m[0] * 4); `C(n, -3)
    q = '{1.25, 1.1}; m = q.min with (item + 0.0); n = int'(m[0] * 100); `C(n, 110)
    q = '{1.25, 1.1}; m = q.min; n = int'(m[0] * 100); `C(n, 110)
  end
endmodule
