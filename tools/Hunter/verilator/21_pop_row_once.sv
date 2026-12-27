// `r = q.pop_front()` of a row of three takes three rows from the queue.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; typedef int r_t[3]; r_t q[$]; r_t r; r_t a='{1,2,3}; initial begin q.push_back(a); q.push_back('{4,5,6}); q.push_back(a); r=q.pop_front(); `C(q.size(),2) `C(r[1],2) `C(r[2],3) end endmodule
