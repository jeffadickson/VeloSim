// Array queries of the locals and arguments of a constant function (IEEE 1800-2023 20.6, 20.7).
module csharp_localqueries;
  function automatic int low(input int x);
    logic [9:4] v;
    v = 0;
    return $low(v) + x;
  endfunction
  function automatic int high(input int x);
    logic [9:4] v;
    int a[2:7];
    v = 0;
    a[2] = 1;
    return $high(v) * 100 + $high(a) * 10 + $low(a) + x;
  endfunction
  function automatic int bits(input int x);
    logic [9:4][3:0] v;
    byte b[3];
    v = 0;
    b[0] = 0;
    return $bits(v) * 1000 + $bits(b) + $size(v) + $left(v) + $right(v) + $size(b) + $bits(x);
  endfunction
  function automatic int loop(input logic [11:3] x);
    int n = 0;
    for (int i = $low(x); i <= $high(x); i++) n += x[i] ? i : 0;
    return n;
  endfunction
  localparam int A = low(1), B = high(1), C = bits(1), D = loop(9'b100000101);
  int one = 1;
  initial begin
    if (A != 5 || B != 973 || C != 24078 || D != 19) $fatal(1, "constant %0d %0d %0d %0d", A, B, C, D);
    if (low(one) != A || high(one) != B || bits(one) != C || loop(9'b100000100 | 9'(one)) != D) $fatal(1, "at run time");
    $display("LOCAL_QUERIES_OK");
    $finish;
  end
endmodule
