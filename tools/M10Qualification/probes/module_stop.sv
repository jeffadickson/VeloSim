`timescale 1ns/1ps
module top;
initial begin
$stop;
$display("AFTER"); $finish;
end
endmodule
