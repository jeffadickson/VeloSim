// Each branch reads state on its own child even when a root field
// has the same name. Multiple paths may refer to the very same leaf.
class Reading;
  rand int x;
  int cap;
  constraint under { x < cap + 1; }
endclass
class Sensor;
  rand Reading left, right;
  rand int mark;
  int cap;
  constraint link { left.x == mark; }
  function new();
    left=new;
    right=new;
    cap=0;
  endfunction
endclass
module t;
  Sensor p;
  initial begin
    p=new;
    p.left.cap=3;
    p.right.cap=9;
    if (!p.randomize() with { left.x==3; right.x==9; }) $stop;
    if (p.mark!=3 || p.left.x!=3 || p.right.x!=9) $stop;
    if (p.randomize() with { left.x==4; right.x==1; }) $stop;
    if (p.mark!=3 || p.right.x!=9 || p.left.x!=3) $stop;
    p.right=p.left;
    p.right.cap=11;
    if (!p.randomize() with { right.x==11; }) $stop;
    if (p.left.x!=11 || p.mark!=11 || p.left.cap!=11 || p.cap!=0) $stop;
    p.left.x.rand_mode(0);
    p.right.cap=4;
    if (p.randomize()) $stop;
    if (p.mark!=11 || p.left.x!=11 || p.right.x!=11) $stop;
    $display("NESTED_STATE_OK");
    $finish;
  end
endmodule
