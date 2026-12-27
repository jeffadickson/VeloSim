// A `primitive` that toggles at each clock edge: the new value of its output comes half a clock late, or never.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
primitive tog (q, c, a);
  output q; reg q; input c, a;
  initial q = 0;
  table
    (01) 1 : 0 : 1;
    (01) 1 : 1 : 0;
    (?0) ? : ? : -;
    ? * : ? : -;
  endtable
endprimitive
module t;
  logic clk = 0; wire q; logic a = 1;
  tog g (q, clk, a);
  initial begin
    #2 clk = 1; #1 `C(q, 1) clk = 0; #1 `C(q, 1)
    clk = 1; #1 `C(q, 0) clk = 0; #1 `C(q, 0) clk = 1; #1 `C(q, 1)
    $finish;
  end
endmodule
