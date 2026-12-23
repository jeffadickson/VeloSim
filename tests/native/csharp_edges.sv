// VSIM-M10-QUAL-190. Siblings could expose partial commits. A recursive
// edge cannot be statically unrolled. Reject both before emission.
class Item;
  rand int x;
endclass
class Pair;
  rand Item a;
  rand Item b;
endclass
class Chain;
  rand Chain link;
endclass
module t;
  initial begin
    automatic Pair p=new;
    automatic Chain c=new;
    if (p.randomize()) $stop;
    if (c.randomize()) $stop;
    $finish;
  end
endmodule
