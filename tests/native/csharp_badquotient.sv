// VSIM-M10-QUAL-207. A disjoint numerator needs a multi-interval inverse.
class C;
  rand int n;
  rand bit [63:0] words[];
  constraint size_rule {words.size()==n/3; n inside {5,10};}
endclass
module t;
  C c;
  initial begin
    c=new;
    if(c.randomize()) $stop;
  end
endmodule
