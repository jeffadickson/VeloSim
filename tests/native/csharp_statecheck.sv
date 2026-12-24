// VSIM-M10-QUAL-205. State checks dispatch through the actual
// class, preserve signed values and do not consume cyclic selections.
class Parent;
  rand longint x;
  longint lo;
  int starts,ends;
  constraint floor {x>=lo;}
  function void pre_randomize(); starts=starts+1; endfunction
  function void post_randomize(); ends=ends+1; endfunction
  function int check(); return randomize(null); endfunction
endclass
class Child extends Parent;
  longint hi;
  constraint ceiling {x<=hi;}
endclass
class Ring;
  randc bit [1:0] x;
  bit [1:0] lo;
  constraint bound {x>=lo;}
endclass
module t;
  Parent p;
  Child c;
  Ring r;
  int seen;
  int old;
  initial begin
    c=new;
    p=c;
    c.lo=-9;
    c.hi=-2;
    c.x=-3;
    if (!p.check() || c.x!=-3 || c.starts!=1 || c.ends!=1) $stop;
    c.x=2;
    if (p.randomize(null) || c.x!=2 || c.starts!=2 || c.ends!=1) $stop;
    c.x=-10;
    if (p.check() || c.x!=-10 || c.starts!=3 || c.ends!=1) $stop;
    r=new;
    r.lo=1;
    repeat (8) begin
      seen=0;
      repeat (3) begin
        if (!r.randomize() || r.x<1) $stop;
        seen=seen | (1<<r.x);
        old=r.x;
        if (!r.randomize(null) || r.x!=old) $stop;
        r.x=0;
        if (r.randomize(null) || r.x!=0) $stop;
      end
      if (seen!=14) $stop;
    end
    r.lo=3;
    if (!r.randomize() || r.x!=3) $stop;
    $display("STATE_VALIDATION_OK");
    $finish;
  end
endmodule
