`timescale 1ns/1ps
module top;
logic a; wire b; assign b = 0;
initial begin a = 0; force b = a; #1; a = 1; #1;
 $display("forced=%0d", b); release b; #1; $display("released=%0d", b); $finish;
end
endmodule
