package q;
  typedef struct packed { bit [3:0] kind; bit signed [7:0] off; bit [3:0] len; } hdr_t;
  class leaf; rand int v; rand bit [7:0] k; constraint c { v inside {[-5:5]}; soft k == 7; } endclass
  class node; rand leaf kids[]; rand leaf one; rand hdr_t h; rand bit [127:0] big; int base=3; rand int total; rand bit [7:0] arr[4]; rand int q[$];
    constraint c_h { h.kind == h.len + 1; h.off < 0; h.kind[0] == 1; }
    constraint c_t { total == one.v + kids[0].v * 2; total > 0; one.k > 100; }
    constraint c_a { unique {arr}; foreach (arr[i]) arr[i] < 6; arr[0] > arr[1]; $countones(arr[2]) == 1; }
    constraint c_q { q.size() inside {[1:3]}; foreach (q[i]) q[i] == i * base; }
    function new(); kids=new[2]; foreach(kids[i]) kids[i]=new; one=new; endfunction
    function bit again(int want); bit ok; ok = randomize() with { total == want; one.v == this.base; }; return ok && total==want && one.v==base; endfunction
  endclass
  class child extends node; int limit=2; constraint c_t { total == limit; } endclass
  class sums; rand bit [31:0] a,b,c; constraint x { a + b == c; a < b; c < 1000; a > 10; (a ^ b) != 3; b >> 2 > 5; c % 4 == 1 || c % 4 == 2; } endclass
  class bad; rand int x; constraint c { x > 5; x < 5; x * x == 7; } endclass
  class mem; rand bit [3:0] idx; bit [7:0] tab[16]; rand bit [7:0] val; rand bit [1:0] sel; constraint c { val inside {tab}; (sel == 1) ? val < 50 : val >= 50; idx inside {[4'd1:4'd14]} && idx != 7; }
   function new(); foreach(tab[i]) tab[i]=i*10; endfunction endclass
endpackage
module t; import q::*;
  `define BAD(n) begin $display("BAD%0d", n); $finish; end
  initial begin node n; child c; sums r; bad b; mem m; node base; int got; longint s; n=new; c=new; r=new; b=new; m=new;
    for (int i=0;i<40;i++) begin
      if (!n.randomize()) `BAD(1)
      if (n.h.kind!=n.h.len+1 || n.h.off>=0 || !n.h.kind[0]) `BAD(2)
      if (n.total!=n.one.v+n.kids[0].v*2 || n.total<=0 || n.one.k<=100 || n.kids[1].k!=7) `BAD(3)
      for (int x=0;x<4;x++) for (int y=0;y<x;y++) if (n.arr[x]==n.arr[y]) `BAD(4)
      if (n.arr[0]<=n.arr[1] || $countones(n.arr[2])!=1) `BAD(5)
      if (n.q.size()<1 || n.q.size()>3) `BAD(6)
      foreach (n.q[k]) if (n.q[k]!=k*3) `BAD(7)
      if (!n.again(5)) `BAD(8)
      base=c; if (!base.randomize() || c.total!=2) `BAD(9)
      if (!base.randomize() with { q.size() == 2; h.len == 4; } || c.q.size()!=2 || c.h.len!=4 || c.total!=2) `BAD(10)
      if (!r.randomize() || r.a+r.b!=r.c || r.a>=r.b || r.c>=1000 || r.a<=10 || (r.a^r.b)==3 || !(r.c%4 inside {1,2})) `BAD(11)
      b.x=77; if (b.randomize() || b.x!=77) `BAD(12)
      if (!m.randomize() || m.val%10 || (m.sel==1)!=(m.val<50) || m.idx==0 || m.idx==15 || m.idx==7) `BAD(13)
      if (n.randomize() with { total < 0; }) `BAD(14)
      s |= n.big[127:64];
    end
    if (s==0) `BAD(15)
    $display("SOLVERRULES_OK"); $finish; end
endmodule
