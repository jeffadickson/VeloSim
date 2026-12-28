// A static variable in a loop of a static function starts at 0 in the first call, but seems to be set already when `always_ff` calls it in a loop.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic clk = 0; int r = 0;
  function static int f(input int x);
    int n; n = 0;
    for (int k = 0; k < 3; k++) begin bit [7:0] l; n = n ^ l; l = 1; end
    return n;
  endfunction
  always_ff @(posedge clk) begin automatic int n = 0; for (int k = 0; k < 3; k++) n = (n << 1) ^ f(0); r <= n; end
  initial begin #1 clk = 1; #1 `C(r, 3) clk = 0; #1 clk = 1; #1 `C(r, 7) end
endmodule
