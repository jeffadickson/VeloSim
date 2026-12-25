// The names in a let's body are those where the let is declared, and its arguments are those where it is used (11.12).
package letscopes_pkg;
  localparam W = 5;
  let P = 11;
  let PP(a) = 30 + a;
  let Q = W + 1;
  let R(a = W, b = 2) = a * 10 + b;
  let S(x) = PP(x) + W;
  function int nested(int v); return PP(v) + P; endfunction
endpackage

module letscopes;
  localparam W = 100;
  int x = 1, y = 3, c = 0, seen = 0;
  logic clk = 0;
  let A(x) = B(1) + x;
  let B(z) = z + x;
  let old(v) = $past(v);
  let D(k = y) = k;
  always #5 clk = ~clk;
  always @(posedge clk) begin
    c <= c + 1;
    if (c > 1 && old(c) == c - 1) seen++;
  end
  function int f(int y); return letscopes_pkg::PP(y) + D; endfunction
  initial begin
    #1 $write("LET %0d %0d %0d %0d %0d %0d %0d %0d", letscopes_pkg::P, letscopes_pkg::PP(6), letscopes_pkg::Q, letscopes_pkg::R,
              letscopes_pkg::R(W), letscopes_pkg::R(.b(x)), letscopes_pkg::S(W), letscopes_pkg::nested(1));
    begin
      int x, y;
      x = 50;
      y = 60;
      $write(" %0d %0d %0d %0d", A(x), B(y), D, f(2));
    end
    #100 $display(" %0d", seen);
    $finish;
  end
endmodule
