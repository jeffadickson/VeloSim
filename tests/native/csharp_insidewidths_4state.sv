// `inside` compares its left side with each item on its own. The left side takes the width and sign of that comparison.
module t;
  logic [7:0] a = 8'hff, b = 8'h01;
  logic c = 1;
  logic signed [3:0] s = -1;
  logic signed [7:0] t8 = 1;
  int calls = 0;
  function automatic logic [7:0] same(input logic [7:0] x);
    return x;
  endfunction
  function automatic logic [7:0] counted(input logic [7:0] x);
    calls++;
    return x;
  endfunction
  initial begin
    // The carry of an 8-bit sum shows only beside a wider item.
    if (!((c ? a + b : 8'd0) inside {9'h100})) $stop;
    if (!((c ? a + b : 8'd0) inside {8'd3, 9'h100})) $stop;
    if ((c ? a + b : 8'd0) inside {8'd3, 9'h000}) $stop;
    if (!((c ? a + b : 8'd0) inside {[9'h0ff:9'h101]})) $stop;
    if (!((same(a) + b) inside {9'h100, 9'h101})) $stop;
    if (!((c ? {60'd0, a} + 68'hffffffffffffff01 : 68'd0) inside {72'h10000000000000000, 72'h5})) $stop;
    // An unsigned item makes its comparison unsigned, so s isn't extended with its sign there.
    if (!((c ? s : t8) inside {16'h000f, 16'd3})) $stop;
    if ((c ? s : t8) inside {16'hffff, 16'd3}) $stop;
    if (!((c ? s : t8) inside {16'd3, -16'sd1})) $stop;
    // A function with an effect runs once.
    if (!((counted(a) + b) inside {8'd3, 9'h100, [10'h200:10'h201]}) || calls != 1) $stop;
    $display("%s", "INSIDEWIDTHS_4STATE_OK");
    $finish;
  end
endmodule
