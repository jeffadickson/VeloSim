// Logic that reads a variable isn't calculated again after `mailbox.get()` stored to it.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; mailbox #(int) m=new; int v=0,y; always_comb y=v+1; logic clk=0; int w; always @(v) w=v*2; initial begin #1 m.put(5); #1 m.put(9); end initial begin m.get(v); #0 `C(y,6) `C(w,10) m.get(v); #0 `C(y,10) `C(w,18) end endmodule
