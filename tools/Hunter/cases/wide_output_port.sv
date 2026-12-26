module m(input logic [75:0] i, output logic [1:0][75:0] o); assign o = i; endmodule
module t; logic [75:0] i = 76'h5a123456789abcdef; logic [1:0][75:0] o; m m(.*); initial #1 $display("%h", o); endmodule
