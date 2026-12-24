// VSIM-M10-QUAL-197. Exact finite search must reject excess work.
class TooLarge;
  rand bit [16:0] x;
  constraint c { $countones(x)==3; }
endclass
module t;
  initial begin
    automatic TooLarge obj=new;
    if (!obj.randomize()) $stop;
    $finish;
  end
endmodule
