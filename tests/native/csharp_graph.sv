// Equality, sharing and failed-draw atomicity across a handle graph.
class Pair;
  class Leaf;
    rand int x;
    constraint bounds { x inside {[1:6]}; }
  endclass
  rand Leaf a,b;
  rand int mirror;
  constraint join_a { a.x == mirror; }
  function new();
    a=new;
    b=new;
  endfunction
endclass

class Base;
  function int hidden(); return 1; endfunction
  virtual function int dynamic_value(); return 3; endfunction
  function int check(); return hidden()+dynamic_value(); endfunction
endclass
class Derived extends Base;
  function int hidden(); return 2; endfunction
  function int dynamic_value(); return 4; endfunction
endclass

module t;
  Pair p;
  Derived d;
  initial begin
    d=new;
    if (d.check()!=5 || d.hidden()!=2) $stop;
    p=new;
    if (!p.randomize() with { a.x==2; b.x==5; }) $stop;
    if (p.mirror!=2 || p.a.x!=2 || p.b.x!=5) $stop;
    if (p.randomize() with { a.x==4; b.x==7; }) $stop;
    if (p.mirror!=2 || p.a.x!=2 || p.b.x!=5) $stop;
    p.b=p.a;
    if (p.randomize() with { a.x==2; b.x==3; }) $stop;
    if (p.a.x!=2 || p.b.x!=2 || p.mirror!=2) $stop;
    if (!p.randomize() with { a.x==4; b.x==4; }) $stop;
    if (p.a.x!=4 || p.b.x!=4 || p.mirror!=4) $stop;
    p.a.x.rand_mode(0);
    if (p.randomize() with { b.x==5; }) $stop;
    if (p.a.x!=4 || p.mirror!=4) $stop;
    $display("GRAPH_OK");
    $finish;
  end
endmodule
