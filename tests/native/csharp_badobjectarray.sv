// A partial edge set imposes no relationship on the last slot.
class Cell;
  rand bit [2:0] x;
endclass
class Partial;
  rand Cell array[3];
  constraint rule_c { array[0].x<array[1].x; }
endclass
module t;
  Partial p;
  initial begin
    p=new;
    if (p.randomize()) $stop;
    $finish;
  end
endmodule
