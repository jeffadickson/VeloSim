// VSIM-M10-QUAL-223. Repetition of a live identity through a base edge.
class Base;
  rand int value;
endclass
class Link extends Base;
  rand Base child;
endclass
module t;
  initial begin
    automatic Link root=new;
    root.child=root;
    if (root.randomize()) $stop;
    $finish;
  end
endmodule
