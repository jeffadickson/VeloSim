// A package may declare a class whose constraints cannot be solved. It runs until something draws such an object.
package lib;
  class plain; rand bit [3:0] x; constraint c { x inside {[4:6]}; } endclass
  class hard;
    rand bit [7:0] list[]; rand bit [99:0] total; int count = 3;
    constraint c { list.size() == count; total == list.sum() with (int'(item) * count); foreach (list[i]) if (i > 0) list[i] % 3 == list[i - 1] % 5; }
    function int size(); return count; endfunction
  endclass
  function int draw(); hard h; h = new; return h.randomize(); endfunction
endpackage
module t;
  import lib::*;
  initial begin
    plain p; hard h; p = new; h = new;
    if (p.randomize() != 1 || p.x < 4 || p.x > 6) $display("wrong draw %0d", p.x);
    if (h.size() != 3) $display("wrong count");
    $display("LIBRANDOM_RUNS");
    if (draw() != 0) $display("drawn without a solution");
    $display("not stopped");
    $finish;
  end
endmodule
