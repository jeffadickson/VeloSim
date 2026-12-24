// VSIM-M10-QUAL-173. State-only handle paths are predicates. Failed
// predicates leave randomized fields untouched, including inherited fields.
localparam int LIMIT=43;
class Cell;
  rand int data;
endclass
class Base;
  int slots[$]={8,9};
  rand int x;
  virtual function int read(); return x; endfunction
endclass
class Target extends Base;
  Cell c=new;
  rand enum { DATA, IDLE } state;
  function Cell cell_ref(); return c; endfunction
  function int step(int i); return i+3; endfunction
endclass
class Client extends Base;
  Target other=new;
  Cell c=new;
  rand enum { IDLE, DATA } state;
  function Cell cell_ref(); return c; endfunction
  function int step(int i); return i-2; endfunction
  function int check();
    int ok;
    x=57;
    c.data=23;
    other.c.data=24;
    other.x=7;
    ok=other.randomize() with { c.data==local::c.data; };
    if (ok || other.x!=7 || other.c.data!=24 || c.data!=23) $stop;
    other.c.data=23;
    ok=other.randomize() with { cell_ref().data==local::cell_ref().data; };
    if (!ok || other.c.data!=23) $stop;
    ok=other.randomize() with { read()==local::read(); };
    if (!ok || other.x!=57 || x!=57) $stop;
    ok=other.randomize() with { state==IDLE; };
    if (!ok || other.state!=1 || state!=0) $stop;
    ok=other.randomize() with { local::state==local::DATA; };
    if (ok || other.state!=1) $stop;
    ok=other.randomize() with { x==local::step(step(4)); };
    if (!ok || other.x!=5) $stop;
    ok=other.randomize() with { x==LIMIT; };
    if (!ok || other.x!=43) $stop;
    if (other.slots.size()!=2 || other.slots[1]!=9) $stop;
    ok=other.randomize() with { foreach(slots[i]) x==i; };
    if (ok || other.x!=43) $stop;
    return 1;
  endfunction
endclass
module t;
  Client client=new;
  initial begin
    if (!client.check()) $stop;
    $display("SCOPED_OK");
    $finish;
  end
endmodule
