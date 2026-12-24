// VSIM-M10-QUAL-213. Out-of-range bounds cannot be truncated.
class P;
  rand bit [1:0] n;
  rand bit [7:0] value;
  constraint c {n inside {[0:5]}; value==8'(2**n);}
endclass
module t;
  P p;
  initial begin
    p=new;
    if (!p.randomize()) $stop;
    $finish;
  end
endmodule
