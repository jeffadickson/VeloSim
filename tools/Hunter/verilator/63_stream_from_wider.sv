// `{<< 33 {a}} = x` into an unpacked array takes the wrong bits if `x` has more bits than `a` (IEEE 1800-2023 11.4.14.3).
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic [2:0] a [2]; logic [11:0] x = 12'b100110_000111; logic [5:0] p;
  initial begin #1 {<< 33 {p}} = x; {<< 33 {a}} = x; `C(p, 6'b100110) `C(a[0], 3'b100) `C(a[1], 3'b110) end
endmodule
