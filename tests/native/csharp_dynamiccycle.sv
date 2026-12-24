// VSIM-M10-QUAL-191. A dynamic restriction cannot reuse a static permutation.
class Small;
  randc bit [3:0] x;
endclass
module t;
  initial begin
    automatic Small s=new;
    if (s.randomize() with {x==4;}) $stop;
    $finish;
  end
endmodule
