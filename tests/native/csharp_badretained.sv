class Child;
  rand int n;
endclass
class Owner;
  rand Child items[];
  constraint c {
    items.size()==2;
    foreach (items[i]) items[i].n<8;
  }
endclass
module t;
  Owner owner;
  initial begin
    owner=new();
    if (!owner.randomize()) $stop;
    if (owner.items[0]>=8) $stop;
    $finish;
  end
endmodule
