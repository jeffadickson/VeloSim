// Real literals must not turn into integer zero when used as a key.
class Bag;
  rand int cells[*];
endclass
module t;
  Bag b;
  initial begin
    b=new;
    b.cells[1.5]=3;
    $finish;
  end
endmodule
