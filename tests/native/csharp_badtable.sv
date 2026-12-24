// VSIM-M10-QUAL-224. Positional array patterns must match the extent.
class Bag;
  int items[3]='{4,5};
endclass
module t;
  initial begin
    automatic Bag b=new;
    $finish;
  end
endmodule
