// A recursive field's declaration does not imply an allocated child.
// Reject an actual live subtree that a single graph cannot represent.
class Item;
  rand Item child;
  rand int x;
  int state_value;
  constraint bound { x > state_value + 1; }
endclass
module t;
  Item obj;
  initial begin
    obj=new;
    obj.state_value=2147483645;
    if (!obj.randomize() || obj.x!=2147483647) $stop;
    obj.child=new;
    if (obj.randomize()) $stop;
    $finish;
  end
endmodule
