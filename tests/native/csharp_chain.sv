// VSIM-M10-QUAL-215. Declaration order intentionally disagrees with solve order.
class Choice;
  rand bit [1:0] y;
  rand bit [1:0] mode;
  constraint order_c { solve mode before y; }
  constraint shape {
    mode inside {[0:2]};
    if (mode==0) y==0;
    else if (mode==1) y inside {[2'd2:2'd3]};
    else y<=3;
  }
endclass
class Chain;
  rand bit [1:0] last, first, middle;
  constraint links {
    solve middle before last;
    solve first before middle;
    first<middle;
    middle<last;
  }
endclass
module t;
  Choice p;
  Chain c;
  int a,b,d,e,f,g;
  initial begin
    p=new;
    p.srandom(316001);
    repeat (6144) begin
      if (!p.randomize()) $stop;
      if (p.mode==0 && p.y==0) a++;
      else if (p.mode==1 && p.y>=2) b++;
      else if (p.mode==2) d++;
      else $stop;
    end
    // One, two and four legal suffixes must not weight the first variable.
    if (a<1750 || a>2350 || b<1750 || b>2350 || d<1750 || d>2350) $stop;
    p.y=1;
    p.y.rand_mode(0);
    if (!p.randomize() || p.mode!=2 || p.y!=1) $stop;
    p.mode=1;
    p.mode.rand_mode(0);
    if (p.randomize() || p.mode!=1 || p.y!=1) $stop;
    c=new;
    c.srandom(316002);
    repeat (4096) begin
      if (!c.randomize()) $stop;
      if (c.first>=c.middle || c.middle>=c.last) $stop;
      if (c.first==1) e++;
      else if (c.middle==1) f++;
      else g++;
    end
    // Of four legal triples, (1,2,3) has probability 1/2.
    if (e<1750 || e>2350 || f<825 || f>1225 || g<825 || g>1225) $stop;
    $display("CHAIN_OK");
    $finish;
  end
endmodule
