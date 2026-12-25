// The start values of automatic variables in a four-state model.
module csharp_startvalues_4state;
  logic [7:0] c, e1, e2, e3, e4, e5;
  int e6;
  always_comb begin automatic logic [7:0] t = c; t = t + 1; e1 = t; end
  always_comb begin
    e2 = 0;
    for (int i = 0; i < 3; i++) begin automatic logic [7:0] t = c; t = t + 8'(i); e2 = e2 + t; end
  end
  always_comb begin automatic logic [7:0] t; if (c[0]) t = 8'h5; e3 = t; end
  always_comb begin automatic logic [7:0] t; t[3:0] = c[3:0]; e4 = t; end
  always_comb begin : outer automatic logic [7:0] t = c; begin automatic logic [7:0] u = t; u = u << 1; t = u; end e5 = t; end
  always_comb begin automatic int n; n = n + 2; e6 = n; end
  initial begin
    c = 8'h13; #1 $display("%b %b %b %b %b %0d", e1, e2, e3, e4, e5, e6);
    c = 8'h42; #1 $display("%b %b %b %b %b %0d", e1, e2, e3, e4, e5, e6);
    c = 8'b1x; #1 $display("%b %b %b %b %b %0d", e1, e2, e3, e4, e5, e6);
    c = 8'h15; #1 $display("%b %b %b %b %b %0d", e1, e2, e3, e4, e5, e6);
    $finish;
  end
endmodule
