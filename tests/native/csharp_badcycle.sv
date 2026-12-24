// VSIM-M10-QUAL-191. Refuse impractically large cycles before emitting a model.
class Big;
  randc bit [31:0] value;
endclass
module t;
  initial begin
    automatic Big b=new;
    if (b.randomize()) $stop;
    $finish;
  end
endmodule
