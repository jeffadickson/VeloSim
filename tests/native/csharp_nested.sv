// VSIM-M10-QUAL-190. Pre hooks must see the previous generation,
// post hooks must see every new value, and failed draws must not commit.
class Leaf;
  rand int x;
  int started;
  int finished;
  constraint pin { x==17; }
  function void pre_randomize();
    started++;
  endfunction
  function void post_randomize();
    if (x!=17) $stop;
    finished++;
  endfunction
endclass
class Middle;
  rand Leaf leaf;
  rand int y;
  int entered;
  int done;
  constraint pin { y==23; }
  function void pre_randomize();
    if (leaf.started!=entered) $stop;
    entered++;
  endfunction
  function void post_randomize();
    done++;
    if (leaf.finished!=done || y!=23) $stop;
  endfunction
endclass
class Root;
  rand Middle mid;
  rand int z;
  int before_count;
  int after_count;
  constraint pin { z==31; }
  function void pre_randomize();
    before_count++;
  endfunction
  function void post_randomize();
    if (z!=31) $stop;
    after_count++;
  endfunction
endclass
module t;
  initial begin
    automatic Root r=new;
    automatic Middle m=new;
    automatic Leaf l=new;
    if (!r.randomize() || r.z!=31) $stop;
    r.mid=m;
    m.leaf=l;
    r.z=92;
    m.y=91;
    l.x=90;
    l.x.rand_mode(0);
    if (r.randomize()) $stop;
    if (r.z!=92 || m.y!=91 || l.x!=90) $stop;
    if (l.started!=1 || m.entered!=1 || r.before_count!=2) $stop;
    if (l.finished!=0 || m.done!=0 || r.after_count!=1) $stop;
    l.x.rand_mode(1);
    if (!r.randomize() with {z==31;}) $stop;
    if (l.started!=2 || m.entered!=2 || r.before_count!=3) $stop;
    if (l.finished!=1 || m.done!=1 || r.after_count!=2) $stop;
    if (r.mid!=m || m.leaf!=l || r.z!=31 || m.y!=23 || l.x!=17) $stop;
    r.rand_mode(0);
    if (!r.randomize()) $stop;
    if (l.started!=2 || m.entered!=2 || r.before_count!=4) $stop;
    if (l.finished!=1 || m.done!=1 || r.after_count!=3) $stop;
    $display("NESTED_OK");
    $finish;
  end
endmodule
