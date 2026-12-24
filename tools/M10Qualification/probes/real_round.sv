`timescale 1ns/1ps
module top;
real a; int x; int y;
initial begin a = 2.5; x = a; a = -2.5; y = a;
 $display("x=%0d y=%0d", x, y); $finish;
end
endmodule
