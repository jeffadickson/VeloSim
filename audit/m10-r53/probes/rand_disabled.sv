`timescale 1ns/1ps
class C;
  rand bit x = 1;
  constraint must_one { x == 1; }
endclass
module top;
  C c; int r;
  initial begin c = new; c.rand_mode(0); r = c.randomize();
    $display("r=%0d x=%0d mode=%0d", r, c.x, c.rand_mode()); $finish;
  end
endmodule
