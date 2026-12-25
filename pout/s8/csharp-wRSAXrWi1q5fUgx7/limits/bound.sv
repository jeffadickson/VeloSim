class Bound;
  rand int data[9:6];
  constraint c { data.sum() with (item) < 1000; }
endclass
module t; Bound b; endmodule
