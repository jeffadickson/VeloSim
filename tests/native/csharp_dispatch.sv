// VSIM-M10-QUAL-223. The same virtual slot can contain a scalar
// child or an object graph. Both must commit before the parent.
virtual class Item;
endclass
class Leaf extends Item;
  rand int value;
  constraint limit { value>=1; value<=5; }
  virtual function bit enabled();
    return bit'(value.rand_mode());
  endfunction
endclass
class Mirror extends Item;
  rand int code;
  rand Leaf child;
  constraint equal { child.value==code; }
  function new();
    child=new;
  endfunction
endclass
class Envelope;
  rand Item payload;
  rand int state;
  constraint valid { state==42; }
endclass
module t;
  initial begin
    automatic Envelope box=new;
    automatic Leaf leaf=new;
    automatic Mirror mirror=new;
    box.payload=leaf;
    if (!box.randomize() || box.state!=42 || leaf.value<1 || leaf.value>5) $stop;
    box.payload=mirror;
    repeat (30) begin
      if (!box.randomize()) $stop;
      if (mirror.code!=mirror.child.value || mirror.code<1 || mirror.code>5) $stop;
    end
    box.state=-1;
    mirror.code=-2;
    mirror.child.value=6;
    mirror.child.value.rand_mode(0);
    if (mirror.child.enabled() || box.randomize()) $stop;
    if (box.state!=-1 || mirror.code!=-2 || mirror.child.value!=6) $stop;
    mirror.child.value=3;
    if (!box.randomize() || mirror.code!=3 || box.state!=42) $stop;
    box.payload=null;
    if (!box.randomize()) $stop;
    $display("DISPATCH_OK");
    $finish;
  end
endmodule
