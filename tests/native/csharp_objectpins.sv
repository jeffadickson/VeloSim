// VSIM-M10-QUAL-220. Hard pins override soft defaults, outer scope
// outranks inner scope and a disabled leaf preserves its old value.
class Leaf;
  rand int unsigned n;
  rand bit flag;
  constraint c { soft n==9; soft flag==0; }
endclass
class Container;
  rand Leaf child;
  rand bit control;
  constraint c { soft control==0; soft child.n==13; soft child.n==15; }
  constraint edge_c { if(control) child.flag==1; }
  function new;
    child=new;
  endfunction
endclass
class Root;
  rand Container box;
  rand Leaf sibling;
  rand Leaf other;
  constraint c { soft sibling.flag==0; soft other.n==17; }
  constraint enabled_c { box.control==1; }
  function new;
    box=new;
    sibling=new;
    other=new;
  endfunction
endclass
module t;
  Root obj;
  initial begin
    obj=new;
    if (!obj.randomize()) $stop;
    if (obj.box.child.n!=15 || obj.box.child.flag!=1 || obj.box.control!=1) $stop;
    if (obj.other.n!=17) $stop;
    if (obj.sibling.flag!=0 || obj.sibling.n!=9) $stop;
    obj.sibling=obj.box.child;
    if (!obj.randomize() || obj.sibling.flag!=1 || obj.sibling.n!=15) $stop;
    obj.sibling.n.rand_mode(0);
    obj.sibling.n=100;
    if (!obj.randomize() || obj.sibling.n!=100) $stop;
    obj.sibling.flag=0;
    obj.sibling.flag.rand_mode(0);
    obj.sibling.n.rand_mode(1);
    if (obj.randomize() || obj.sibling.n!=100 || obj.sibling.flag!=0) $stop;
    $display("OBJECT_PINS_OK");
    $finish;
  end
endmodule
