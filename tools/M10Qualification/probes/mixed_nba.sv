`timescale 1ns/1ps
module top;
  logic [7:0] x, y;
  initial begin
    x <= 8'd42;
    y[3:0] <= 4'd5;
    #0;
    x = 8'd12;
    y = 8'hAF;
    $display("active=%0d,%0d", x, y);
    #1;
    $display("committed=%0d,%0d", x, y);
    $finish;
  end
endmodule
