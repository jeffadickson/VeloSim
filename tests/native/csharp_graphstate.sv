// VSIM-M10-QUAL-195. A selected array and graph leaves must
// commit together. Referenced inactive handles supply state only.
class Child;
  rand int x;
endclass
class Owner;
  rand Child live;
  Child state;
  Child unused;
  rand int a[];
  constraint match { live.x==state.x; }
  constraint count { a.size()==3; }
endclass
module t;
  initial begin
    automatic Owner obj=new;
    automatic Child source=new;
    automatic Child target=new;
    obj.live=target;
    obj.state=source;
    obj.a=new[2];
    obj.a[0]=23;
    obj.a[1]=41;
    source.x=67;
    target.x=99;
    target.x.rand_mode(0);
    if (obj.randomize()) $stop;
    if (obj.a.size()!=2 || obj.a[0]!=23 || obj.a[1]!=41) $stop;
    if (source.x!=67 || target.x!=99) $stop;
    target.x.rand_mode(1);
    obj.a.rand_mode(0);
    if (obj.randomize() || target.x!=99 || obj.a.size()!=2) $stop;
    obj.a.rand_mode(1);
    if (!obj.randomize() || target.x!=67 || source.x!=67 || obj.a.size()!=3) $stop;
    source.x=-7;
    if (!obj.randomize() || target.x!=-7 || source.x!=-7) $stop;
    obj.state=target;
    repeat (8) begin
      if (!obj.randomize() || obj.state.x!=obj.live.x || obj.a.size()!=3) $stop;
    end
    $display("GRAPH_STATE_OK");
    $finish;
  end
endmodule
