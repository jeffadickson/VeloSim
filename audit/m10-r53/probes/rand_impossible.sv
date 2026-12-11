`timescale 1ns/1ps
class C;
  rand bit x = 0;
  constraint impossible { x == 0; x == 1; }
endclass
module top;
  C c; int r;
  initial begin c = new; r = c.randomize();
    $display("r=%0d x=%0d", r, c.x); $finish;
  end
endmodule
