// Equivalent actuals share storage after assignment conversion. Only
// the width parameter controls the field range, zero is a valid tag.
class Packet #(type T = int, int W = 4, int Tag = 0, int Mirror = W);
  static int count = 0;
  T data;
  bit [Mirror-1:0] mask;
  function int tag();
    return Tag;
  endfunction
endclass
module t;
  Packet#(.Tag(-5), .W(7), .T(logic)) a;
  Packet#(logic, 7, -5, 7) b;
  Packet#(logic, 7) c;
  initial begin
    a = new;
    b = a;
    c = new;
    a.data = 1;
    a.mask = 7'h65;
    a.count = 11;
    if (b.mask != 7'h65 || b.data != 1) $fatal(1,"member width");
    if (b.tag() != -5 || c.tag() != 0) $fatal(1,"tag");
    if (b.count != 11 || c.count != 0) $fatal(1,"specialization");
    $display("MIXED_OK");
    $finish;
  end
endmodule
