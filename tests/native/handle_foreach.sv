// QUAL-155. The same handles live in two slots. Updates must follow
// object identity, including through an indexed class member.
class Entry;
  rand bit [7:0] val;
  rand bit [3:0] tag;
endclass
class Batch;
`ifdef QUEUE
  rand Entry items[$];
`else
  rand Entry items[];
`endif
  function void load(Entry a, Entry b);
`ifdef QUEUE
    items.push_back(a);
    items.push_back(b);
    items.push_back(a);
`else
    items=new[3];
    items[0]=a;
    items[1]=b;
    items[2]=a;
`endif
  endfunction
endclass
module t;
  Entry a,b,held;
  Batch batch;
  int idx;
  initial begin
    a=new; b=new; batch=new;
    a.val=7; b.val=11;
    batch.load(a,b);
    if (batch.items.size()!=3) $stop;
    idx=2;
    held=batch.items[idx];
    if (held!=a || held==b) $stop;
    held.tag=9;
    if (a.tag!=9 || b.tag!=0) $stop;
`ifdef DIRECT
    if (batch.items[idx].val!=7) $stop;
    batch.items[0].val=27;
    if (a.val!=27 || batch.items[idx].val!=27 || b.val!=11) $stop;
`endif
`ifdef DRAW
    if (batch.randomize() with {
      foreach (items[i]) { items[i].val > 30; items[i].val < 200; items[i].tag > 0; }
    } == 0) $stop;
    if (a.val<=30 || a.val>=200 || b.val<=30 || b.val>=200) $stop;
    if (a.tag==0 || b.tag==0 || batch.items.size()!=3) $stop;
    if (batch.items[2]!=a || batch.items[1]!=b || batch.items[0]!=a) $stop;
`endif
    $display("container identity checked");
    $finish;
  end
endmodule
