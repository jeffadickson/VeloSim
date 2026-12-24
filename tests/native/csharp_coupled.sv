// VSIM-M10-QUAL-195. A coupled length needs a joint plan.
class Leaf;
  rand int x;
endclass
class Owner;
  rand Leaf child;
  rand int n;
  rand int data[];
  constraint link { child.x==n; }
  constraint length { data.size()==n; }
endclass
module t;
  initial begin
    automatic Owner obj=new;
    if (obj.randomize()) $stop;
    $finish;
  end
endmodule
