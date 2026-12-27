// `(~x) >> n` and `(~x) / n`, calculated in 32 bits, are signed if `x` is an element or a member of up to 16 bits. A plain variable is right.
// In Verilator 5.050: wrong result, with and without -O0 (its C++ inverts a promoted int). Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic [3:0] w[2] = '{9, 9}, v = 9; struct {logic [3:0] y;} s = '{9}; logic [31:0] r; logic [1:0] n = 1;
  initial begin
    #1 r = (~w[1]) >> n; `C(r, 32'h7ffffffb)
    r = (~w[1]) / 2'd2; `C(r, 32'h7ffffffb)
    r = (~s.y) >>> n; `C(r, 32'h7ffffffb)
    r = (~v) >> n; `C(r, 32'h7ffffffb)
  end
endmodule
