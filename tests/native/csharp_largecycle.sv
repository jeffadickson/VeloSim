// VSIM-M10-QUAL-222. A restricted domain still exceeds the bag limit.
class Big;
  randc bit [31:0] value; constraint c { value < 100000; }
endclass
module t;
  initial begin
    automatic Big b=new;
    if (b.randomize()) $stop;
    $finish;
  end
endmodule
