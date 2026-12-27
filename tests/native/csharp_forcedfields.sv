// Stores with "=" to a forced field, or through a virtual interface to a forced signal, leave the forced bits alone.
interface bus; logic [7:0] d, e; logic [7:0] m[2]; endinterface
module first;
  bus b(); virtual bus v = b; typedef struct {int a; string s; real r; logic [7:0] q[2];} s_t; s_t s, sa[2], z; logic clk = 0; int n = 1;
  function automatic void put(output int x); x = 55; endfunction
  function void whole(); s = z; sa[1] = z; endfunction
  initial begin z = '{7, "z", 7.5, '{1, 2}}; s = z; sa = '{z, z}; b.d = 0; b.e = 0; b.m[1] = 0;
    force b.d = 3; force b.m[1] = 4; force s.a = n; force s.r = 2.5; force s.q[1] = 9; force sa[1].a = 11; force b.e[3:0] = 4'ha;
    v.d = 77; v.e = 78; v.m[1] = 78; #1 $display("%h %h %h", b.d, b.e, b.m[1]);
    s.a = 5; $display("%0d", s.a); s = z; $display("%0d %g %0d %s", s.a, s.r, s.q[1], s.s); s.r = 1; s.q[1] = 3; $display("%g %0d", s.r, s.q[1]); s.q = '{5, 6}; $display("%0d %0d", s.q[0], s.q[1]);
    put(s.a); $display("%0d", s.a); whole(); $display("%0d %0d", s.a, sa[1].a); sa = '{z, z}; $display("%0d", sa[1].a); sa[1].a = 3; sa[1] = '{a: 1, s: "q", r: 2, q: '{0, 0}}; $display("%0d", sa[1].a);
    s.a++; s.a += 4; $display("%0d", s.a); {s.a, n} = {32'd6, 32'd2}; $display("%0d %0d", s.a, n); void'($sscanf("99", "%d", s.a)); $display("%0d", s.a);
    #1 $display("%0d %0d %g", s.a, sa[1].a, s.r); release s.a; release s.r; s.a = 1; s = z; $display("%0d %g %0d", s.a, s.r, s.q[1]); end
endmodule
interface bus2; logic [7:0] d; logic [7:0] m[2]; logic [70:0] w; endinterface
module second;
  bus2 b(); virtual bus2 v = b; typedef struct {int a; string s; real r; logic [7:0] q[2];} s_t; s_t s, z, c, y; logic clk = 0; int n = 1, k = 0;
  assign c.a = n + 1; assign c.r = n; int seen; always_comb seen = c.a + s.a; always_comb begin y = z; y.a = n * 2; end
  always @(posedge clk) begin k <= k + 1; v.d <= 8'(k); v.w <= 71'(k); s <= z; s.a <= k; b.m[k[0]] <= 8'(k); end
  always @(posedge clk) begin if (k == 2) begin force b.d = 8'h33; force b.w[70:66] = 5'h15; force c.a = k; force s.a = k + 100; force s.q[1] = 8'(k); force y.a = 8'(k + 50); end
    if (k == 5) begin release b.d; release b.w[70:66]; release c.a; release s.a; release s.q[1]; end end
  initial begin z = '{7, "z", 7.5, '{1, 2}}; s = z; b.m[0] = 0; b.m[1] = 0;
   repeat (8) begin #5 clk = 1; #2 $display("%0d %h %h %0d %0d %0d %0d %0d", k, b.d, b.w, c.a, s.a, s.q[1], seen, y.a); n = k; #3 clk = 0; end $finish; end
endmodule
module t; first a(); second b(); endmodule
