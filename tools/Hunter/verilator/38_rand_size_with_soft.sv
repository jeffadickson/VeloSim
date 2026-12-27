// `randomize() with {soft ...}` breaks the limits that another constraint gives the size of a queue.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; class C; rand bit [15:0] f; rand bit [15:0] q[$]; constraint k {q.size() inside {[2:5]};} endclass C c=new; int bad=0; initial begin repeat(16) begin if (!c.randomize() with {soft (f<10);}) bad++; else if (!(c.q.size() inside {[2:5]})) bad++; end `C(bad,0) end endmodule
