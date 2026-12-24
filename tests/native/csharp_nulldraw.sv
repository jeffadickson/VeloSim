// VSIM-M10-QUAL-188. Only randomize on a null handle can fail
// normally. No callbacks or candidate side effects may run.
class Item;
  rand int x;
  int visits;
  function void pre_randomize();
    visits++;
  endfunction
endclass
module t;
  initial begin
    Item a;
    Item alias_item;
    a=null;
    if (a.randomize()!=0) $stop;
    if (a.randomize() with {x==7;}) $stop;
    if (a!=null) $stop;
    a=new;
    alias_item=a;
    if (!a.randomize()) $stop;
    if (a.visits!=1) $stop;
    a=null;
    void'(a.randomize());
    if (alias_item.visits!=1) $stop;
    if (!alias_item.randomize() with {x==7;}) $stop;
    if (alias_item.visits!=2 || alias_item.x!=7) $stop;
    $display("NULL_DRAW_OK");
    $finish;
  end
endmodule
