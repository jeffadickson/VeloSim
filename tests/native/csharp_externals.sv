// VSIM-M10-QUAL-209. Methods with the same name bind their own class.
// Explicit and implicit prototypes share the usual interval checks.
class P;
  rand int x;
  int calls;
  extern function void step();
  extern constraint bound;
  constraint ordinary;
  constraint optional_rule;
  constraint empty {}
endclass
class Q;
  int calls;
  extern function void step();
endclass
constraint P::bound {x>7;}
constraint P::ordinary {x<9;}
function void P::step();
  calls=calls+1;
  this.srandom(14);
endfunction
function void Q::step();
  calls=calls+5;
endfunction
module t;
  P p;
  Q q;
  initial begin
    p=new;
    q=new;
    p.step();
    q.step();
    p.step();
    if(p.calls!=2 || q.calls!=5) $stop;
    if(!p.randomize() || p.x!=8) $stop;
    $display("EXTERNAL_MEMBERS_OK");
    $finish;
  end
endmodule
