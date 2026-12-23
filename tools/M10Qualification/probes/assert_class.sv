`timescale 1ns/1ps
class C;
task fail; assert (0); endtask
endclass
module top;
C c;
initial begin c = new; c.fail(); $display("AFTER"); $finish; end
endmodule
