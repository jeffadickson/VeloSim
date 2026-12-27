// `force` on a signal of one instance also reaches another instance of the module.
// In Verilator 5.050: wrong result, only with -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module m(input logic clk, input logic [3:0] a, output logic [3:0] o); logic [3:0] w; assign w=a; assign o=w; endmodule
module t; logic clk=0; logic [3:0] o1,o2; m u1(clk,4'd3,o1); m u2(clk,4'd5,o2); initial begin #1 force u1.w=4'd9; #1 `C(o1,4'd9) `C(o2,4'd5) release u1.w; #1 `C(o1,4'd3) end endmodule
