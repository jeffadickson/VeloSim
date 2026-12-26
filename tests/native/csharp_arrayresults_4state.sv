// Four-state functions that return arrays, whole arrays of texts and reals, and texts made from numbers.
module t(input clk);
  typedef reg [7:0] row_t [0:3]; typedef string txt_t [2]; typedef real num_t [1:0]; typedef int cnt_t [2:4]; typedef reg [3:0] mat_t [2][3];
  reg [7:0] n = 0; txt_t g; row_t m; num_t r; mat_t w;
  function automatic row_t mk(input [7:0] x); mk[0] = x; mk[x[1:0]] = 8'h5; if (x == 2) return '{1, 2, 3, x}; endfunction
  function automatic txt_t words(input int x, input txt_t y); y[0] = {y[1], "!"}; words[1] = $sformatf("%0d", x); if (x > 2) return y; endfunction
  function automatic cnt_t cnt(input int x); for (int i = 2; i < 5; i++) if (i != x) cnt[i] = i * x; endfunction
  task automatic nums(input num_t y, output num_t z); z = '{y[0], y[1] + 1.5}; endtask
  function automatic mat_t mat(input mat_t y); mat = y; mat[1][n[1:0]] = 4'bx1z0; endfunction
  function row_t stat(input [7:0] x); if (x[0]) stat[x[2:1]] = x; endfunction
  task automatic fill(output txt_t o, inout num_t q); o[1] = "f"; q[0] = q[0] + 1; endtask
  always @(posedge clk) begin
    automatic string a [2:0] = '{"x", "yy", $sformatf("%0d", n)}; automatic string b [2:0] = a; automatic txt_t c; automatic num_t d = '{default: 0.5}; automatic string s = "hello";
    n <= n + 1; if (n == 6) $finish;
    m = mk(n); $display("%h %h %h %h", m[0], m[1], m[2], m[3]);
    g = words(n, g); $display("'%s' '%s' '%s' %s %s %s", g[0], g[1], c[0], b[2], b[1], b[0]);
    c = '{default: "d"}; nums(d, d); $display("%s %f %f", c[1], d[1], d[0]); fill(c, d); $display("'%s' %s %f", c[0], c[1], d[0]);
    begin automatic cnt_t k = cnt(n); $display("%0d %0d %0d", k[2], k[3], k[4]); end
    w = mat(w); $display("%b %b %b", w[0][0], w[1][0], w[1][1]);
    m = stat(n); $display("%h %h %h %h", m[0], m[1], m[2], m[3]);
    s.putc(1, "A" + n); s.putc(n, "z"); $display("%s", s); a[1].itoa(-n - 1); g[0].hextoa(n * 100); b[2].realtoa(1.5); s.bintoa(n); $display("%s %s %s %s", a[1], g[0], b[2], s);
  end
endmodule
