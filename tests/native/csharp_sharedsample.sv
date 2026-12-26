// A clocking block and an assertion read wires that nothing else reads. A function that equal
// instances share must still store them.
module m #(parameter int K = 1) (input logic clk, input logic [15:0] a, output logic [15:0] y);
  logic [15:0] mid;
  logic odd;
  clocking cb @(posedge clk);
    input mid;
  endclocking
  assign mid = (a << 3) + (a ^ 16'h55aa) * 16'h1235;
  assign odd = ^(a * 16'h0101);
  always @(negedge clk) y <= cb.mid + 16'(K);
  int seen = 0;
  cover property (@(posedge clk) odd) seen++;
endmodule
module t;
  logic clk = 0;
  logic [15:0] x = 3, a, b, c;
  m #(1) u0(clk, x, a);
  m #(2) u1(clk, x ^ 16'h0f0f, b);
  m #(3) u2(clk, x + 16'd77, c);
  always #5 clk = ~clk;
  always @(posedge clk) x <= x * 16'd5 + 16'd1;
  initial begin
    repeat (20) @(posedge clk);
    #6 $display("%h %h %h %0d %0d %0d", a, b, c, u0.seen, u1.seen, u2.seen);
    $finish;
  end
endmodule
