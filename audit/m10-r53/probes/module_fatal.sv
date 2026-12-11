`timescale 1ns/1ps
module top;
initial begin
$fatal(1, "AUDIT_FATAL");
$display("AFTER"); $finish;
end
endmodule
