`timescale 1ns/1ps
module top(input bit [7:0] source, driver, output wire [7:0] observed,
           output logic [7:0] held);
  assign observed = ~driver;
  initial begin
    force observed = source;
    force held = source;
    #1;
    release held;
    release observed;
    #1 $finish;
  end
endmodule
