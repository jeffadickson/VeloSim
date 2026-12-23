// QUAL-156. Separate parent selection, element selection and sizing.
// The same handle occupies slots 0 and 2. The other object's frozen
// value makes a mistaken uniform constraint infeasible.
class Entry;
  rand bit [7:0] val;
  rand bit [3:0] tag;
  constraint bounds { tag inside {[1:7]}; }
endclass
class Batch;
  rand Entry items[];
  function new();
    items=new[3];
    items[0]=new;
    items[1]=new;
`ifdef DISTINCT
    items[2]=new;
`else
    items[2]=items[0];
`endif
  endfunction
endclass
module t;
  Batch batches[3];
  Batch one;
  Entry a,b;
  int idx,ok;
  initial begin
    foreach (batches[i]) batches[i]=new;
    idx=1;
    one=batches[idx];
    a=one.items[0];
    b=one.items[1];
    batches[0].items[0].val=88;
    batches[2].items[0].val=99;
    b.val=4;
`ifndef MOVABLE
    b.val.rand_mode(0);
`endif
    repeat (8) begin
      a.val=0;
      a.tag=0;
`ifdef PARENT_ONLY
      ok=batches[idx].randomize();
`elsif SIMPLE_CHILD
      ok=one.randomize() with { items[0].val==35; };
`elsif RELATIVE_CHILD
      ok=batches[idx].randomize() with { items[0].val==35; };
`elsif FULL_PATH
      ok=batches[idx].randomize() with { batches[idx].items[0].val==35; };
`elsif ALIAS_SLOT
      ok=batches[idx].randomize() with { batches[idx].items[2].val==35; };
`elsif SIZED_RANGE
      ok=batches[idx].randomize() with {
        batches[idx].items[0].val>8'd10;
        batches[idx].items[0].val<8'd200;
        batches[idx].items[0].tag>0;
      };
`else
      $fatal(1,"choose a probe");
`endif
      $display("ok=%0d a.val=%0d a.tag=%0d b.val=%0d b.tag=%0d",ok,a.val,a.tag,b.val,b.tag);
      if (ok==0) $stop;
      if (a.tag<1 || a.tag>7 || b.tag<1 || b.tag>7) $stop;
`ifndef MOVABLE
      if (b.val!=4) $stop;
`endif
      if (batches[0].items[0].val!=88 || batches[2].items[0].val!=99) $stop;
      if (one.items[0]!=a || one.items[1]!=b) $stop;
`ifdef DISTINCT
      if (one.items[2]==a || one.items[2]==b) $stop;
`else
      if (one.items[2]!=a) $stop;
`endif
`ifdef SIZED_RANGE
      if (a.val<=10 || a.val>=200) $stop;
`elsif PARENT_ONLY
      if (batches[idx]!=one) $stop;
`else
      if (a.val!=35) $stop;
`endif
    end
    $display("selected child checked");
    $finish;
  end
endmodule
