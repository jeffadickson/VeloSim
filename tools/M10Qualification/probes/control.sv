`timescale 1ns/1ps
module top;
  initial begin
    if ((7 + 5) != 12) $fatal(1, "ARITHMETIC");
    $display("PASS");
    $finish;
  end
endmodule
