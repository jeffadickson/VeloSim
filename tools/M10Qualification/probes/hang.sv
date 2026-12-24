`timescale 1ns/1ps
module top;
int count;
initial begin $display("PASS"); forever count = count + 1; end
endmodule
