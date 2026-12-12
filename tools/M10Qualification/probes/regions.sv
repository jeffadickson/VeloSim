`timescale 1ns/1ps
module top;
  int a;
  initial begin
    a = 7;
    a <= 8;
    a <= 9;
    #0;
    $display("inactive=%0d", a);
    #3 $display("later=%0d at=%0t", a, $time);
    $finish;
  end
  initial begin
    #1 $display("first=%0d at=%0t", a, $time);
    #1 $display("second=%0d at=%0t", a, $time);
  end
endmodule
