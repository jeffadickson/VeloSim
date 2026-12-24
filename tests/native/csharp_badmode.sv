// VSIM-M10-QUAL-192. A mode setter is a task. Reject use as
// a value rather than changing the mask and reporting success.
class Item;
  rand bit [7:0] x;
  constraint keep { x==2; }
endclass
module t;
  initial begin
    automatic Item a=new;
    if (a.keep.constraint_mode(0)) $stop;
    $finish;
  end
endmodule
