// Each level re-exports the concrete nested type under a different name.
interface child_if #(parameter int K=1) ();
  typedef logic [K-1:0] part_t;
endinterface
interface outer_if #(parameter int N=2) ();
  child_if #(N*3) inner();
  typedef inner.part_t item_t;
endinterface
module receiver(outer_if src);
  typedef src.item_t local_t;
  local_t bits;
  initial begin
    bits = '1;
    if ($bits(bits)!=15 || bits!=15'h7fff) $stop;
  end
endmodule
module t;
  outer_if #(5) left();
  outer_if #(7) right();
  typedef left.item_t small_t;
  typedef right.inner.part_t large_t;
  receiver check_left(left);
  initial begin
    #1;
    if ($bits(small_t)!=15 || $bits(large_t)!=21) $stop;
    if (left.inner.K!=15 || right.inner.K!=21) $stop;
    $display("TYPE_CHAIN_OK");
    $finish;
  end
endmodule
