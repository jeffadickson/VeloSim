// A cyclic selector cannot silently become a fresh independent bit.
class Invalid;
  rand bit mode;
  rand bit [3:0] data;
  randc bit [1:0] cycle;
  constraint pick { (mode==1'b0) -> data==4'h3; }
endclass
module t;
  Invalid i;
  initial begin
    i=new();
    if (!i.randomize()) $stop;
    $finish;
  end
endmodule
