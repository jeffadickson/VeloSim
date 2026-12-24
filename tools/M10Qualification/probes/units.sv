`timescale 10ns/100ps
module top;
  initial begin
    #2;
    $display("units=%0d ticks=%0t", $time, $time);
    $finish;
  end
endmodule
