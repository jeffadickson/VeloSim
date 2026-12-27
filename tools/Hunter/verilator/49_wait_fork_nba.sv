// A nonblocking store right after `wait fork` comes too late, at the next time at which something runs, when nothing was forked.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  int a = 0, b = 0, c = 0;
  initial begin wait fork; a <= 1; end
  initial begin #10 wait fork; b <= 1; end
  initial begin #10 fork #5; join_none wait fork; c <= 1; end
  initial begin #5 `C(a, 1) #7 `C(b, 1) #7 `C(c, 1) $finish; end
endmodule
