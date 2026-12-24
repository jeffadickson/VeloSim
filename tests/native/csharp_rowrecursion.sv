// A recursive field's declaration does not imply an allocated child.
// A live recursive child with independent container storage is outside
// the scalar traversal. Never silently omit its queue.
class Item;
  rand Item child;
  rand int q[$];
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
