// Queues or associative arrays of fixed rows whose elements have over 64 bits.
// In Verilator 5.050: internal error, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; typedef logic [79:0] w_t; typedef w_t r_t[2]; r_t q[$]; r_t m[string]; r_t a='{80'h1,80'h2}; initial begin q.push_back(a); m["x"]=a; `C(q[0][1],80'h2) `C(m["x"][0],80'h1) q[0][1]=80'h7; `C(q[0][1],80'h7) end endmodule
