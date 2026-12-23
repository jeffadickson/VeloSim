// VSIM-M10-QUAL-223. A graph cannot omit a base's random fields.
class Base;
  rand int inherited;
endclass
class Leaf;
  rand int value;
endclass
class Mirror extends Base;
  rand int code;
  rand Leaf child;
  constraint equal { child.value==code; }
endclass
module t;
  initial begin
    automatic Mirror mirror=new;
    if (mirror.randomize()) $stop;
    $finish;
  end
endmodule
