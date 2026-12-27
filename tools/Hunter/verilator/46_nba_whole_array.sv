// `a <= b` for whole unpacked arrays does nothing in an `initial` block, and after a wait in any block.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t; logic [7:0] r [2], v [2]; initial begin v='{1,2}; r<=v; #1 `C(r[0],1) `C(r[1],2) end endmodule
