// Check derived and inherited data, declaration order and null handles.
class Parent;
  bit [7:0] data;
  int counter;
endclass
class Derived extends Parent;
  bit [3:0] tag;
  logic [68:0] wide;
endclass
module t;
  Derived item;
  Parent base_item;
  initial begin
    if ($sformatf("%p",item) != "null") $fatal(1,"null pattern");
    item = new;
    item.data = 8'h0b;
    item.counter = -3;
    item.tag = 4'h5;
    item.wide = 69'h10_0000_0000_0000_0001;
    base_item = item;
    if ($sformatf("%p",item) != "'{tag:'h5, wide:'h100000000000000001, data:'hb, counter:'hfffffffd}")
      $fatal(1,"member order or representation");
    if ($sformatf("%p",base_item) != $sformatf("%p",item)) $fatal(1,"dynamic type");
    $display("CLASS_PATTERN_OK");
    $finish;
  end
endmodule
