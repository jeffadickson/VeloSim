`timescale 1ns/1ps
module top;
logic [3:0] a; logic [1:0] index;
initial begin a = 4'b1111; index = 2'bxx;
 $display("unknown=%0d", $isunknown(a[index])); $finish;
end
endmodule
