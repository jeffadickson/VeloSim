// The nested interface is wider than its default. A projected port and
// a direct hierarchical read must observe the same cell and no other.
interface sub_if #(parameter int W=3);
  logic [W-1:0] data;
endinterface
interface bundle_if;
  sub_if #(9) inner();
  int tag;
endinterface
module writer(bundle_if b[1:0][0:1]);
  initial begin
    b[0][1].inner.data = 9'h1a1;
    b[1][0].inner.data = 9'h10f;
    b[1][0].tag = 3;
    #1;
    if (b[1][0].inner.data != 9'h10f) $stop;
  end
endmodule
module wrapper;
  bundle_if cells[1:0][0:1]();
  writer u(cells);
endmodule
module t;
  wrapper h();
  initial begin
    #2;
    if (h.cells[0][1].inner.data != 9'h1a1) $stop;
    if (h.cells[1][0].inner.data != 9'h10f) $stop;
    if (h.cells[1][0].tag != 3) $stop;
    $display("NESTED_IF_OK");
    $finish;
  end
endmodule
