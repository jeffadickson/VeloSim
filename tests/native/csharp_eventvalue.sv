// An event control on an expression wakes when its value changes, and only
// then (IEEE 1800-2023 9.4.2).
module t;
  int a = 0, b = 0;
  logic [3:0] bits = 0;
  int sums = 0, calls = 0, compares = 0, joined = 0, copies = 0;
  int sums0, calls0, compares0, joined0;
  function automatic int half(int v); return v / 2; endfunction
  always @(a + b) sums = sums + 1;
  always @(half(a)) begin calls = calls + 1; copies = a; end
  always @(a < b) compares++;
  always @({bits[0] ^ bits[1], bits[3]}) joined++;
  initial begin
    #1;
    sums0 = sums; calls0 = calls; compares0 = compares; joined0 = joined;
    a = 1; #1;                // sum 1
    a = 2; b = -1; #1;        // sum 1 again, half 1, still a >= b
    b = 7; #1;                // sum 9, a < b
    a = 3; #1;                // sum 10, half 1
    bits = 4'b0011; #1;       // both operands change, the values do not
    bits = 4'b0100; #1;
    bits = 4'b1001; #1;
    if (sums - sums0 != 3) $fatal(1, "sum %0d", sums - sums0);
    if (calls - calls0 != 1 || copies != 2) $fatal(1, "call %0d %0d", calls - calls0, copies);
    if (compares - compares0 != 1) $fatal(1, "compare %0d", compares - compares0);
    if (joined - joined0 != 1) $fatal(1, "concat %0d", joined - joined0);
    $display("EVENT_VALUE_OK");
    $finish;
  end
endmodule
