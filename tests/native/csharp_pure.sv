// VSIM-M10-QUAL-209. A pure constraint is an inherited obligation.
// Calls through the abstract handle must evaluate the actual implementation.
virtual class Base;
  pure constraint bound;
endclass
virtual class Middle extends Base;
endclass
class SmallPacket extends Middle;
  rand int x;
  constraint bound {x==17;}
endclass
class LargePacket extends Base;
  rand int x;
  constraint bound {x==103;}
endclass
module t;
  Base b;
  SmallPacket p;
  LargePacket q;
  initial begin
    p=new;
    q=new;
    b=p;
    if(!b.randomize() || p.x!=17) $stop;
    b=q;
    if(!b.randomize() || q.x!=103 || p.x!=17) $stop;
    $display("PURE_CONSTRAINT_OK");
    $finish;
  end
endmodule
