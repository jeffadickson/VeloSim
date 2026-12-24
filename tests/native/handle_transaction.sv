// QUAL-155. The same handles live in two slots. Updates must follow
// object identity, including through an indexed class member.
class Entry;
  rand bit [7:0] val;
  rand bit [3:0] tag;
  constraint bounds { val==37; tag inside {[1:6]}; }
endclass
class Batch;
`ifdef QUEUE
  rand Entry items[$];
`else
  rand Entry items[];
`endif
  rand int stamp;
  constraint stamp_c { stamp==42; }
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
    batch=new;
    // Empty containers keep their shape.
    if (batch.randomize()==0) $stop;
    if (batch.items.size()!=0 || batch.stamp!=42) $stop;
    a=new; b=new;
    batch.load(a,b);
    repeat (16) begin
      a.val=7; b.val=11;
      a.tag=9; b.tag=10;
      batch.stamp=71;
      b.val.rand_mode(0);
      if (batch.randomize()!=0) $stop;
      if (a.val!=7 || b.val!=11 || a.tag!=9 || b.tag!=10 || batch.stamp!=71) $stop;
      b.val.rand_mode(1);
      if (batch.randomize()==0) $stop;
      if (batch.items.size()!=3 || batch.stamp!=42) $stop;
      if (a.val!=37 || b.val!=37 || a.tag<1 || a.tag>6 || b.tag<1 || b.tag>6) $stop;
      if (batch.items[0]!=a || batch.items[1]!=b || batch.items[2]!=a) $stop;
    end
`ifdef STREAM_CHECK
    // Compare a duplicate handle against exactly one direct draw from
    // the same seed. Only the local generator format is compared.
    held=new;
    held.srandom(2238);
    a.srandom(2238);
    if (held.randomize()==0) $stop;
    if (batch.randomize()==0) $stop;
    if (held.get_randstate()!=a.get_randstate()) $stop;
    if (held.val!=a.val || held.tag!=a.tag) $stop;
    batch.items.rand_mode(0);
    a.val=2;
    if (batch.randomize() with {foreach (items[k]) {items[k].val>3;}} != 0) $stop;
    if (a.val!=2) $stop;
    batch.items.rand_mode(1);
    if (batch.randomize() with {foreach (items[k]) {items[k].val<3;}} != 0) $stop;
    if (a.val!=2) $stop;
`endif
    $display("atomic draw checked");
    $finish;
  end
endmodule
