// VSIM-M10-QUAL-218. Four strict triples, then a frozen middle
// anchor. Repeated handles cannot satisfy a strict chain.
class Item;
  rand bit [1:0] v;
endclass
class Ordered;
  rand Item rows[3];
  constraint linked {
    foreach (rows[i]) if (i!=0) rows[i].v>rows[i-1].v;
  }
  function new();
    foreach (rows[i]) rows[i]=new;
  endfunction
endclass
class Bounded;
  rand Item rows[2];
  constraint bounds { foreach (rows[k]) rows[k].v inside {[1:2]}; }
  function new();
    foreach (rows[i]) rows[i]=new;
  endfunction
endclass
module t;
  Ordered p;
  Bounded b;
  Item mid;
  int a,c,d,e;
  initial begin
    p=new;
    p.srandom(319001);
    repeat (4096) begin
      if (!p.randomize()) $stop;
      if (p.rows[0].v>=p.rows[1].v || p.rows[1].v>=p.rows[2].v) $stop;
      if (p.rows[0].v==1) a++;
      else if (p.rows[1].v==2) c++;
      else if (p.rows[2].v==3) d++;
      else e++;
    end
    if (a<820 || a>1228 || c<820 || c>1228 || d<820 || d>1228 || e<820 || e>1228) $stop;
    mid=p.rows[1];
    mid.v=1;
    mid.v.rand_mode(0);
    if (!p.randomize() || p.rows[0].v!=0 || mid.v!=1 || p.rows[2].v<2) $stop;
    mid.v=3;
    p.rows[0].v=2;
    p.rows[2].v=1;
    if (p.randomize()) $stop;
    if (p.rows[0].v!=2 || mid.v!=3 || p.rows[2].v!=1) $stop;
    mid.v.rand_mode(1);
    p.rows[2]=mid;
    if (p.randomize()) $stop;
    if (p.rows[0].v!=2 || mid.v!=3) $stop;
    b=new;
    b.rows[0]=mid;
    b.rows[1]=mid;
    if (!b.randomize() || mid.v<1 || mid.v>2) $stop;
    $display("OBJECT_ARRAY_OK");
    $finish;
  end
endmodule
