// `always @(r[0:3] or r[5:7]) v = r;` also runs when only another bit of `r` changes. Number 28 is the same for fields.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic [0:7] r = 0; logic [7:0] v, w;
  always @(r[0:3] or r[5:7]) v = r;
  always @(r[5:7]) w = r;
  initial begin #1 r = 8'h01; #1 r[4] = 1; #1 `C(v, 1) `C(w, 1) r[0] = 1; #1 `C(v, 8'h89) `C(w, 1) end
endmodule
