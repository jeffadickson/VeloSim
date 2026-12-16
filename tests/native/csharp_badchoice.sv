// VSIM-M10-QUAL-226. The two equalities have no shared field.
class Broken;
  rand int a,b,c,d;
  constraint axes { a == b || c == d; }
endclass
module t;
  initial begin
    automatic Broken p=new;
    if (!p.randomize()) $stop;
    $finish;
  end
endmodule
