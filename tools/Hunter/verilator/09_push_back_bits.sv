// `push_back(a + b)` calculates with the bits of `a` and `b`, not with those of the queue's elements.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int q[$]; logic [31:0] l[$]; logic [7:0] a=200,b=100; logic [63:0] z[$]; initial begin #1 q.push_back(a+b); `C(q[0],300) l.push_back(a+b); `C(l[0],300) l.push_back(~a); `C(l[1],32'hffffff37) z.push_back(a*b); `C(z[0],20000) q.push_front(a+b); `C(q[0],300) end endmodule
