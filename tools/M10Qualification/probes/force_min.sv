`timescale 1ns/1ps
module top;
  logic [7:0] src;
  wire [7:0] dst;
  assign dst = 8'd0;
  initial begin
    src = 8'd56;
    force dst = src;
    #1 force dst = 8'd99;
    src = 8'd77;
    #1 $display("replacement=%0d", dst);
    $finish;
  end
endmodule
