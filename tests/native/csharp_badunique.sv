// Different per-index intervals require a matching solver.
class Different;
  rand bit [2:0] a[2];
  constraint c { unique {a}; a[0]<3; a[1]>3; }
endclass
module t;
  Different d;
  initial begin
    d=new;
    if (!d.randomize()) $stop;
    $finish;
  end
endmodule
