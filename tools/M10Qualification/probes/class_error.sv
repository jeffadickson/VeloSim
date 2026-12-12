`timescale 1ns/1ps
class C;
task fail; $error("AUDIT_ERROR"); endtask
endclass
module top;
C c;
initial begin c = new; c.fail(); $display("AFTER"); $finish; end
endmodule
