`timescale 1ns/1ps
module top;
initial begin $error("AUDIT_ERROR"); $display("AFTER"); $finish; end
endmodule
