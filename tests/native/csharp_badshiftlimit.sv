class Field;
  rand bit [64:0] data;
  int unsigned width;
  constraint limit { if (64 > width) data < (64'd1 << width); }
endclass
module t;
  Field f;
  initial begin
    f=new;
    if (f.randomize()) $stop;
    $finish;
  end
endmodule
