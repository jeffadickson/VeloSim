class Cycle;
  rand int a[2];
  rand int b[2];
  constraint ab { solve a[0] before b[1]; }
  constraint ba { solve b[1] before a[0]; }
endclass
module t;
  Cycle c;
  initial begin
    c=new();
    if (!c.randomize()) $stop;
    $finish;
  end
endmodule
