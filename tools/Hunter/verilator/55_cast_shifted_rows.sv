// `5'(rows >> n)`, where `rows` is a packed array of rows, shifts only the lowest bits of `rows` that the cast keeps.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic [3:0][7:0] rows = 32'h56565656; int n = 6;
  initial begin #1 `C(5'(rows >> n), 5'h19) `C(5'(rows >>> n), 5'h19) `C(5'({rows} >> n), 5'h19) end
endmodule
