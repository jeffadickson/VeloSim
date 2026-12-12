`timescale 1ns/1ps
module top;
initial begin $not_a_real_system_task(); $display("PASS"); $finish; end
endmodule
