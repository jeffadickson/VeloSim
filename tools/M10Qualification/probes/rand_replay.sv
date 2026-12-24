`timescale 1ns/1ps
class C;
  rand int x;
endclass
module top;
  C c; string state; int r; int saved;
  initial begin c = new; c.srandom(123); state = c.get_randstate();
    r = c.randomize(); saved = c.x; c.set_randstate(state); r = c.randomize();
    $display("same=%0d", saved == c.x); $finish;
  end
endmodule
