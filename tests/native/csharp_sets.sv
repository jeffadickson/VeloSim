// VSIM-M10-QUAL-185. Check an independent read against the same live
// collection used as the membership source for a scope draw.
package pkg;
  typedef int Queue[$];
  typedef Queue Alias;
  typedef int Dynamic[];
  typedef int Fixed[3];
  class Sets;
    Dynamic dyn;
    Fixed fixed_values;
    Queue q;
  endclass
endpackage
module t;
  import pkg::*;
  initial begin
    automatic Sets s=new;
    automatic Alias one='{17};
    automatic int x=77;
    if (one.size()!=1 || one[0]!=17) $stop;
    if (x inside {s.q}) $stop;
    if (std::randomize(x) with {x inside {s.q};}) $stop;
    if (x!=77) $stop;
    s.q='{4,10,26};
    s.dyn=new[3];
    s.dyn='{3,8,11};
    s.fixed_values='{19,29,39};
    repeat (24) begin
      if (!std::randomize(x) with {x inside {s.q};}) $stop;
      if (!(x inside {s.q}) || !(x inside {4,10,26})) $stop;
      if (x inside {s.dyn}) $stop;
      if (!std::randomize(x) with {x inside {s.dyn};}) $stop;
      if (!(x inside {3,8,11}) || !(x inside {s.dyn})) $stop;
      if (!std::randomize(x) with {x inside {s.fixed_values};}) $stop;
      if (!(x inside {19,29,39}) || !(x inside {s.fixed_values})) $stop;
    end
    s.q='{45};
    if (!std::randomize(x) with {x inside {s.q};}) $stop;
    if (x!=45 || s.q.size()!=1 || 4 inside {s.q}) $stop;
    if (!std::randomize(x) with {x inside {one};}) $stop;
    if (x!=17) $stop;
    $display("SET_OK");
    $finish;
  end
endmodule
