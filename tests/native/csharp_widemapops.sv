// Distinct high limbs with equal low limbs reject accidental uint64_t
// projections. The product wraps modulo 2**130 and the keys are sparse.
module t;
  initial begin
    bit [129:0] values[int];
    bit [129:0] results[$];
    bit [129:0] result;
    int keys[$];
    values[3]=130'h100000000000000000001;
    values[9]=130'h200000000000000000001;
    values[17]=130'h100000000000000000001;
    keys=values.unique_index();
    keys.sort();
    if (keys.size()!=2 || keys[0]!=3 || keys[1]!=9 || values.num()!=3) $stop;
    results=values.unique();
    if (results.size()!=2 || results[1]!=130'h200000000000000000001) $stop;
    results=values.min();
    if (results.size()!=1 || results[0]!=130'h100000000000000000001) $stop;
    results=values.max();
    if (results.size()!=1 || results[0]!=130'h200000000000000000001) $stop;
    result=values.sum();
    if (result!=130'h400000000000000000003) $stop;
    result=values.product;
    if (result!=130'h400000000000000000001) $stop;
    result=values.xor();
    if (result!=130'h200000000000000000001) $stop;
    values.delete();
    result=values.and;
    if (result!=0) $stop;
    $display("WIDE_MAP_OPS_OK");
    $finish;
  end
endmodule
