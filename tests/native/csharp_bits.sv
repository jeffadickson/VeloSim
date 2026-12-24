// VSIM-M10-QUAL-197. Exhaust every frozen four-bit pattern.
// The expected count uses individual bits, independent of the built-in.
class Count;
  rand bit [3:0] x;
  constraint c { $countbits(x,'0)==2; }
endclass
class Wide;
  rand bit [63:0] value;
  constraint c { $countones(value)==1; }
endclass
class Pair;
  rand bit [3:0] x;
  rand bit [3:0] y;
  constraint nz { x>0; }
  constraint log { y==4'($clog2(x)); }
endclass
module t;
  initial begin
    automatic Count a=new;
    automatic Wide b=new;
    automatic Pair p=new;
    automatic int ones;
    automatic int ok;
    a.x.rand_mode(0);
    for (int i=0; i<16; i++) begin
      a.x=i;
      ones=(i&1)+((i>>1)&1)+((i>>2)&1)+((i>>3)&1);
      ok=a.randomize();
      if (ok!=(ones==2) || a.x!=i) $stop;
    end
    b.value.rand_mode(0);
    b.value=64'h8000000000000000;
    if (!b.randomize() || b.value!=64'h8000000000000000) $stop;
    b.value=3;
    if (b.randomize() || b.value!=3) $stop;
    p.x=11;
    p.y=7;
    p.y.rand_mode(0);
    if (p.randomize() || p.x!=11 || p.y!=7) $stop;
    p.y=3;
    repeat (32) begin
      if (!p.randomize() || p.x<5 || p.x>8 || p.y!=3) $stop;
    end
    $display("BITS_OK");
    $finish;
  end
endmodule
