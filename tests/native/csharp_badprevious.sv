class Child;
  rand logic [3:0] data[4];
  constraint c { foreach(data[k]) data[k]==data[k-1]; }
endclass
module t;
  Child p;
  initial begin
    p=new;
    if (p.randomize()) $stop;
    $finish;
  end
endmodule
