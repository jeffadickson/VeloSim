// A width forwarded to a base and a nested field must select the same
// physical layout, even when a later declaration supplies the local value.
class Row #(parameter N = 3);
  bit [N-1:0] data;
  function int width();
    return N;
  endfunction
endclass
class Child #(int P = 4) extends Row#(P);
endclass
class Holder #(parameter N = 5);
  Row#(LAST + 1) item;
  localparam LAST = N - 1;
  function new();
    item = new;
  endfunction
  function int width();
    return item.width();
  endfunction
endclass
module t;
  Child#(9) a;
  Child#(4) b;
  Holder#(7) c;
  initial begin
    a = new;
    b = new;
    c = new;
    a.data = '1;
    b.data = '1;
    if (a.data != 511 || b.data != 15) $fatal(1, "inherited storage");
    if (a.N != 9 || b.N != 4 || a.width() != 9 || b.width() != 4) $fatal(1, "base");
    if (c.width() != 7 || Row#(8)::N != 8) $fatal(1, "nested");
    $display("CLASS_FORWARD_OK");
    $finish;
  end
endmodule
