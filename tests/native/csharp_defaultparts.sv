// The value after default: goes to every element, also when it is a concatenation with as many parts as the array has
// elements (IEEE 1800-2023 10.9.1). Verilator 5.050 prints the same lines.
module t;
  logic [3:0] a = 3, b = 9, c;
  logic [7:0] w[2], v[2], r[2], one[1], n[2][2], g[2][2], i[3];
  logic [3:0] q[4], u[5];
  logic clk = 0;
  assign v = '{default: {a, b}};
  assign u = '{default: a + 4'd1};
  always_comb w = '{default: {a, b}};
  always_comb q = '{default: {4{a[0]}}};
  always_comb n = '{default: {b, a}};
  always @(posedge clk) begin
    r <= '{default: {b, a}};
    one <= '{default: {a, a}};
  end
  function automatic logic [15:0] f(input logic [3:0] x);
    logic [7:0] t[2] = '{default: {x, ~x}};
    return {t[0], t[1]};
  endfunction
  initial begin
    #1 clk = 1;
    i = '{0: {b, b}, default: {a, b}};
    g[1] = '{default: {b, b}};
    #1 $display("%h%h %h%h %h%h %h", w[0], w[1], v[0], v[1], r[0], r[1], one[0]);
    $display("%h%h%h%h %h%h %h%h%h%h", q[0], q[1], q[2], q[3], u[0], u[4], n[0][0], n[0][1], g[1][0], g[1][1]);
    $display("%h%h%h %h", i[0], i[1], i[2], f(5));
    $finish;
  end
endmodule
