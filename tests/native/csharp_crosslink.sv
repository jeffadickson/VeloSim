// A relation crossing a live recursive edge cannot be solved as
// independent local windows. Reject the draw before emitting a model.
class Node;
  rand Node link;
  rand int x;
  constraint coupled { x == link.x; }
endclass
module t;
  Node root;
  initial begin
    root=new;
    root.link=new;
    if (!root.randomize()) $stop;
    $finish;
  end
endmodule
