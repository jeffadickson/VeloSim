`timescale 1ns/1ps
module top;
int x;
initial begin x = 1; x <= 2; $display("before=%0d", x);
 #1; $display("after=%0d", x); $finish;
end
endmodule
