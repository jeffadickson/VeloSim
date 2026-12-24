// VSIM-M10-QUAL-226. The diagonal of the union has one copy.
// Include inherited bounds, a base alias and a separate child instance.
class Point;
  rand int a, b;
  constraint axes { a >= 0; a < 2; b >= 0; b < 2; }
endclass
class Vector extends Point;
  rand int c;
  rand Point child;
  constraint choose { a == c || c == b; }
  function new();
    child=new;
  endfunction
endclass
module t;
  initial begin
    automatic Vector p=new;
    automatic Point refp=p;
    int diagonal;
    int high;
    int low;
    p.srandom(340001);
    repeat (6000) begin
      if (!refp.randomize()) $stop;
      if (p.c!=p.a && p.c!=p.b) $stop;
      if (p.a<0 || p.a>1 || p.b<0 || p.b>1) $stop;
      if (p.child.a<0 || p.child.a>1) $stop;
      if (p.a==p.b) diagonal++;
      else if (p.c==1) high++;
      else low++;
    end
    if (diagonal<1750 || diagonal>2250) $stop;
    if (high<1750 || high>2250 || low<1750 || low>2250) $stop;
    p.c=9;
    p.c.rand_mode(0);
    p.child.a=37;
    if (p.randomize()) $stop;
    if (p.c!=9 || p.child.a!=37) $stop;
    p.choose.constraint_mode(0);
    if (!p.randomize() || p.c!=9) $stop;
    p.c.rand_mode(1);
    if (!p.randomize() with { c == -7; }) $stop;
    if (p.c!=-7) $stop;
    refp.constraint_mode(1);
    if (p.choose.constraint_mode==0) $stop;
    if (p.randomize() with { c == -7; }) $stop;
    p.child.axes.constraint_mode(0);
    if (refp.axes.constraint_mode==0) $stop;
    refp.axes.constraint_mode(0);
    if (!p.randomize() with { c == -7; }) $stop;
    if (p.c!=-7 || (p.a!=-7 && p.b!=-7)) $stop;
    $display("UNION_OK");
    $finish;
  end
endmodule
