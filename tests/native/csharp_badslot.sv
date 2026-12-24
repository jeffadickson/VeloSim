// VSIM-M10-QUAL-206. An invalid subscript cannot wrap to a valid one.
class C;
  rand bit [1:0] values[3];
  constraint bad {unique {values[1], values[3]};}
endclass
module t;
  C c;
  initial begin
    c=new;
    if (c.randomize()) $stop;
  end
endmodule
