// `'{a >>> 1, a / n}` with signed values is calculated as unsigned if the array's elements are unsigned.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic signed [7:0] a=-8; logic signed [7:0] n=3; logic [7:0] u[2]; logic [7:0] v[2]; initial begin #1 u='{a>>>1,a/n}; `C(u[0],8'hfc) `C(u[1],8'hfe) v='{a%n,a>>>2}; `C(v[0],8'hfe) `C(v[1],8'hfe) end endmodule
