`timescale 1ns/1ps
module top(input bit [7:0] enabled, data_in, output bit [7:0] observed);
  initial begin
    // Allow the host to drive both inputs after model construction.
    #1;
    for (int i = 0; i < 8; ++i)
      if (enabled[i]) observed[i] <= ~data_in[i];
    #0 observed = data_in;
    #1 $finish;
  end
endmodule
