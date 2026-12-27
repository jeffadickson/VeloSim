// `case` in a generate block takes a signed item for negative, though the unsigned expression makes the comparison unsigned.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  int got, run = 1;
  logic [32:0] v = 33'h1ffffffff;
  case (33'h1ffffffff) 4'shf: initial got = 2; default: initial got = 1; endcase
  initial begin case (v) 4'shf: run = 2; endcase #1 `C(got, 1) `C(run, 1) end
endmodule
