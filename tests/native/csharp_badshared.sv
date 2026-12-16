// VSIM-M10-QUAL-210. Disabling a shared constraint on randc
// would need to invalidate every outstanding instance permutation.
class Ring;
  randc bit [2:0] x;
  static constraint limited { x<3; }
endclass
module t;
  Ring r;
  initial begin
    r=new;
    r.limited.constraint_mode(0);
    if (!r.randomize()) $stop;
    $finish;
  end
endmodule
