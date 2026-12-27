// A task that waits for an event it got as an argument misses it.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; event e; int n=0; task w(event x); @x; n++; endtask initial w(e); initial begin #3 ->e; #1 `C(n,1) end endmodule
