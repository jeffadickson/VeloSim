`timescale 1ns/1ps
module top;
  initial begin
    // Deliberately wrong expected value: the positive oracle must reject this.
    if ((7 + 5) != 13) $fatal(1, "ARITHMETIC");
    $display("PASS");
    $finish;
  end
endmodule
