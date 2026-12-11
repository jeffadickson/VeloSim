`timescale 1ns/1ps
class C;
  rand bit x = 0; int pre = 0; int post = 0;
  constraint must_one { x == 1; }
  function void pre_randomize(); pre++; endfunction
  function void post_randomize(); post++; endfunction
endclass
class D extends C; endclass
module top;
  D c; int r;
  initial begin c = new; r = c.randomize();
    $display("r=%0d x=%0d pre=%0d post=%0d", r, c.x, c.pre, c.post); $finish;
  end
endmodule
