`timescale 1ns/1ps
module top;
initial begin assert (0); $display("AFTER"); $finish; end
endmodule
