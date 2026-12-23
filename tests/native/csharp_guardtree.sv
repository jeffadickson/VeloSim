// A disabled preference must disappear even without a hard override.
class Leaf;
  rand bit [3:0] value;
  constraint pref { soft value == 4'h9; }
endclass
class Box;
  bit [1:0] mode;
  rand Leaf leaf;
  rand bit [3:0] code;
  constraint pref { soft code == 4'h3; }
  constraint select_c {
    (mode==2'd1) -> disable soft leaf.value;
    if (mode==2'd2) { disable soft code; code==4'hc; }
    else { disable soft leaf.value; leaf.value==4'h5; }
  }
  function new(); leaf=new(); endfunction
endclass
class Loose;
  bit relax;
  rand Leaf leaf;
  constraint select_c { (relax==1'b1) -> disable soft leaf.value; }
  function new(); leaf=new(); endfunction
endclass
// Opposite guards cover every possible selector. A disabled target can
// force the solver into the second region or make both impossible.
class Gate;
  rand bit mode;
  rand bit [3:0] data;
  constraint cases {
    (mode==1'b0) -> data==4'h3;
    (mode==1'b1) -> data==4'h8;
  }
endclass
class Preference;
  rand bit mode;
  rand bit [3:0] data;
  constraint prefer { (mode==1'b1) -> soft data==4'h5; }
endclass
module t;
  Gate g;
  Preference p;
  Box b;
  Loose x;
  int n;
  initial begin
    b=new();
    x=new();
    x.srandom(363001);
    repeat (32) begin
      b.mode=0;
      if (!b.randomize() || b.code!=3 || b.leaf.value!=5) $stop;
      b.mode=2;
      if (!b.randomize() || b.code!=12 || b.leaf.value!=9) $stop;
      x.relax=0;
      if (!x.randomize() || x.leaf.value!=9) $stop;
      x.relax=1;
      if (!x.randomize()) $stop;
      if (x.leaf.value!=9) n++;
    end
    if (n==0) $stop;
    g=new();
    p=new();
    g.srandom(364001);
    p.srandom(364002);
    g.data.rand_mode(0);
    p.data.rand_mode(0);
    p.data=6;
    repeat (64) begin
      g.data=8;
      if (!g.randomize() || g.mode!=1 || g.data!=8) $stop;
      g.data=3;
      if (!g.randomize() || g.mode!=0 || g.data!=3) $stop;
      if (!p.randomize() || p.mode!=0 || p.data!=6) $stop;
    end
    g.data=1;
    if (g.randomize() || g.mode!=0 || g.data!=1) $stop;
    if (!p.randomize() with { mode==1'b1; }) $stop;
    if (p.mode!=1 || p.data!=6) $stop;
    $display("GUARDS_OK");
    $finish;
  end
endmodule
