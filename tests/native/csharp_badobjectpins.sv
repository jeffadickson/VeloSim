class Leaf;
  rand int unsigned n;
  rand bit flag;
  constraint c { soft n==9; soft flag==0; }
endclass
class Root;
  rand Leaf child;
  rand bit control;
  constraint edge_c { if(control) child.n==7; }
endclass
module t;
  Root obj;
  initial begin
    obj=new;
    if (obj.randomize()) $stop;
    $finish;
  end
endmodule
