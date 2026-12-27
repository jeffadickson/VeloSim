// `foreach` over a fixed array of queues that starts at 3 counts from the wrong index.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; int q[3:5][$]; int s=0; initial begin q[3]='{1}; q[5]='{7}; foreach(q[i]) s+=i*q[i].size(); `C(s,8) foreach(q[i,j]) s+=q[i][j]; `C(s,16) end endmodule
