// Start values of variables that use an element or a method of an array of queues.
module csharp_rowinitials;
  typedef struct packed {logic [7:0] a; logic [3:0] b;} r_t;
  int m[3][$]; string s[int][]; logic [95:0] w[$][$]; r_t p[int][$];
  int size = m[1].size(); int bare = m[0].size; bit any = m[2].size != 0; int one = m[1][2]; int sum = m[1].sum() + 1; logic [95:0] wide = w[1][1];
  function automatic void fill(); m = '{'{1, 2}, '{3, 4, 5}, '{}}; s[4] = '{"ab", "cde"}; w = '{'{7}, '{8, 96'h1 << 90}}; p[2] = '{12'h345}; endfunction
  class c; int a = m[1].size; int b = m[1][0] * 2; string d = s[4][0]; logic [95:0] e = w[0][0]; endclass
  function automatic int f(int a); int x = m[a].size; logic y = m[a].size != 0; string z = s[4][a]; logic [95:0] v = w[a][0]; int q = m[a][$]; return x * 10000 + y * 1000 + z.len() * 100 + 32'(v) * 10 + q; endfunction
  c h;
  initial begin
    $display("%0d %0d %0d %0d %0d %h", size, bare, any, one, sum, wide); fill();
    begin
      automatic int x = m[1].size; automatic int y = m[1][1]; automatic string z = s[4][1]; automatic logic [95:0] v = w[1][1]; automatic logic [7:0] pa = p[2][0].a; automatic logic [3:0] pb = p[2][0].b + 1;
      h = new; $display("%0d %0d %s %h %0d %0d", h.a, h.b, h.d, h.e, f(0), f(1)); $display("%0d %0d %s %h %0h %0h", x, y, z, v, pa, pb);
    end
    for (int i = m[1].size; i > 0; i--) begin automatic int e = m[1][i - 1]; $write("%0d ", e); end $display;
    begin automatic int t2 = m[0].size; m[0].push_back(t2); end begin automatic int t2 = m[0].size; $display("%0d %p", t2, m[0]); end
    #1; begin automatic int t3 = m[1].size + 1; $display("%0d", t3); end
    fork begin automatic int t4 = m[1][$]; #1 $display("%0d", t4); end join
    $finish;
  end
endmodule
