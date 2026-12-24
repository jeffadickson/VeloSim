`timescale 1ns/1ps
module top;
initial begin $display("BEFORE"); $finish; $display("AFTER"); end
final $display("FINAL");
endmodule
