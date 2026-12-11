`timescale 1ns/1ps
module top;
task fail;
$stop;
endtask
initial begin fail(); $display("AFTER"); $finish; end
endmodule
