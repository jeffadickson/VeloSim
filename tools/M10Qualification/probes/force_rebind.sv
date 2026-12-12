`timescale 1ns/1ps
module top;
  logic [7:0] a, c, v;
  wire [7:0] net_out;
  assign net_out = ~c;
  initial begin
    a = 3;
    c = 48;
    force net_out = a;
    force v = a;
    a = 7;
    #0 $display("inactive=%0d,%0d", net_out, v);
    a <= 9;
    #1 $display("after_nba=%0d,%0d", net_out, v);
    release v;
    force net_out = c;
    c = 56;
    a = 12;
    #1 $display("replaced=%0d,held=%0d", net_out, v);
    release net_out;
    force net_out = 8'd99;
    c = 77;
    #1 $display("constant=%0d", net_out);
    release net_out;
    #1 $display("restored=%0d", net_out);
    $finish;
  end
endmodule
