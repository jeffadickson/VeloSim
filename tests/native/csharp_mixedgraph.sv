// VSIM-M10-QUAL-214. There are three equally feasible tuples:
// (1,2), (1,3), (2,3). Choosing the larger member first biases (1,2).
class Small;
  rand int v;
  constraint range_v { v inside {[1:2]}; }
endclass
class Pair;
  rand Small child;
  rand int u;
  function new(); child=new; endfunction
  constraint linked { u inside {[2:3]}; u>child.v; }
endclass
class Chain;
  rand Pair mid;
  rand int x;
  function new(); mid=new; endfunction
  constraint ordered { x<mid.child.v; x inside {[1:3]}; }
endclass
class SignedPair;
  rand Small child;
  rand int u;
  function new(); child=new; endfunction
  constraint linked { u inside {[-4:-1]}; u<child.v; child.v inside {[2:2]}; }
endclass
module t;
  SignedPair s;
  Pair p;
  Chain c;
  int a,b,d;
  initial begin
    p=new;
    p.srandom(315001);
    repeat (6144) begin
      if (!p.randomize()) $stop;
      if (p.u==2 && p.child.v==1) a++;
      else if (p.u==3 && p.child.v==1) b++;
      else if (p.u==3 && p.child.v==2) d++;
      else $stop;
    end
    if (a<1750 || a>2350 || b<1750 || b>2350 || d<1750 || d>2350) $stop;
    c=new;
    if (!c.randomize()) $stop;
    if (c.x!=1 || c.mid.child.v!=2 || c.mid.u!=3) $stop;
    c.x=3;
    c.x.rand_mode(0);
    c.mid.u=17;
    c.mid.child.v=21;
    if (c.randomize()) $stop;
    if (c.x!=3 || c.mid.u!=17 || c.mid.child.v!=21) $stop;
    s=new;
    repeat (32) begin
      if (!s.randomize()) $stop;
      if (s.u < -4 || s.u > -1 || s.child.v!=2) $stop;
    end
    $display("MIXED_GRAPH_OK");
    $finish;
  end
endmodule
