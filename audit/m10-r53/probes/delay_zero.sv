`timescale 1ns/1ps
module top;
initial begin $display("a=%0t", $time); #0; $display("b=%0t", $time); #2; $display("c=%0t", $time); $finish; end
endmodule
