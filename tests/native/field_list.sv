// Lists temporarily activate properties. They do not persistently enable
// a disabled rand field, replace handles or visit unselected siblings.
class Leaf;
  rand int a;
  rand int b;
  int kept;
  function void pair();
    if (!randomize(a,kept)) $stop;
  endfunction
endclass
class Derived extends Leaf;
  rand int extra;
endclass
class Box;
  Leaf item;
  int state;
endclass
class Envelope;
  Box box;
  rand int outer;
endclass
module t;
  Envelope env;
  Derived d;
  Leaf p;
  int changes,i,ok;
  initial begin
    env=new;
    env.box=new;
    d=new;
    p=d;
    env.box.item=p;
    env.outer=15;
    p.a.rand_mode(0);
    d.extra=81;
    p.b=42;
    p.a=1;
    p.kept=3;
    p.pair();
    if (p.b!=42 || d.extra!=81 || p.a.rand_mode()!=0) $stop;
    if (p.a==1 || p.kept==3) $stop;
    p.kept=3;
    p.a=1;
    env.box.state=17;
    ok=env.randomize(box);
    if (!ok || p.a!=1 || p.b!=42 || env.box.state!=17 || d.extra!=81) $stop;
    changes=0;
    for (i=0;i<32;++i) begin
      p.a=1;
      p.b=42;
      d.extra=81;
      env.box.state=17;
      ok=env.randomize(box.item,env.box.item.a,box.state);
      if (!ok || env.outer!=15 || p.kept!=3 || p.a.rand_mode() || env.box.item!=p) $stop;
      if (p.a!=1) changes|=1;
      if (p.b!=42) changes|=2;
      if (d.extra!=81) changes|=4;
      if (env.box.state!=17) changes|=8;
    end
    if (changes!=15) $stop;
    p.a=25;
    ok=env.randomize(box.item);
    if (!ok || p.a!=25 || p.kept!=3 || env.outer!=15) $stop;
    $display("field list checked");
    $finish;
  end
endmodule
