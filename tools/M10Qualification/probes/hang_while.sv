`timescale 1ns/1ps
module top;
// A real observable C-library operation prevents an optimizer deleting a
// side-effect-free C++ infinite loop. Output stays bounded while the host hangs.
initial begin $display("PASS"); while (1) $fflush(); end
endmodule
