// VSIM-M10-QUAL-222. The single-source plan cannot drop a second word.
class Pair;
  rand bit [7:0] x,y;
  rand bit a,b;
  constraint c { a==^x; }
  constraint d { b==|y; }
endclass
module t;
  initial begin
    automatic Pair obj=new;
    if (obj.randomize()) $stop;
    $finish;
  end
endmodule
