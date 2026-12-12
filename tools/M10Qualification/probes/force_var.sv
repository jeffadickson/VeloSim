`timescale 1ns/1ps
module top;
int x;
initial begin x = 1; force x = 2; x = 3; $display("forced=%0d", x);
 release x; $display("released=%0d", x); x = 4; $display("written=%0d", x); $finish;
end
endmodule
