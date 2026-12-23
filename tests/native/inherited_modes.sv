// The mode on a rand handle belongs to its parent. The referenced
// object's individual modes survive disabling and re-enabling that edge.
class Payload;
  rand int fixed_word, data;
  constraint bounded { data==9; }
endclass
class Parent;
  rand Payload child;
  rand int lo;
  constraint positive { lo>0; }
  function new();
    child=new;
  endfunction
endclass
class Packet extends Parent;
  rand int hi;
  constraint ordered { hi>lo; }
  constraint cap { hi<10; }
  function void setup();
    child.fixed_word.rand_mode(0);
    child.data.rand_mode(1);
    child.rand_mode(0);
    if (child.rand_mode || child.fixed_word.rand_mode || !child.data.rand_mode()) $stop;
    lo.rand_mode(0);
    if (lo.rand_mode || !hi.rand_mode()) $stop;
  endfunction
endclass
class Single;
  rand int x;
endclass
module t;
  Packet p;
  Payload alias_child;
  Single s;
  int ok,i,old;
  initial begin
    p=new;
    s=new;
    alias_child=p.child;
    p.setup();
    p.child.fixed_word=15;
    p.child.data=12;
    p.lo=8;
    ok=p.randomize();
    if (!ok || p.lo!=8 || p.hi!=9 || alias_child.data!=12) $stop;
    p.child.rand_mode(1);
    if (!p.child.rand_mode() || p.child.fixed_word.rand_mode || !p.child.data.rand_mode) $stop;
    for (i=-2; i<=11; ++i) begin
      p.lo=i;
      p.child.data=16;
      old=p.hi;
      ok=p.randomize() with { hi>5; };
      if (ok!=(i>0 && i<9)) $stop;
      if (ok && (p.hi<=i || p.hi<=5 || p.hi>=10 || alias_child.data!=9)) $stop;
      if (!ok && (p.hi!=old || alias_child.data!=16)) $stop;
      if (p.lo!=i || p.child.fixed_word!=15 || p.child!=alias_child) $stop;
    end
    p.rand_mode(0);
    if (p.lo.rand_mode || p.hi.rand_mode || p.child.rand_mode) $stop;
    if (!alias_child.data.rand_mode || alias_child.fixed_word.rand_mode) $stop;
    if (p.randomize()) $stop;
    s.x=1000;
    s.x.rand_mode(0);
    ok=s.randomize() with { x!=1000; };
    if (ok || s.x!=1000) $stop;
    s.rand_mode(1);
    ok=s.randomize() with { x!=1000; x>=999; x<=1001; };
    if (!ok || (s.x!=999 && s.x!=1001)) $stop;
    $display("inherited modes checked");
    $finish;
  end
endmodule
