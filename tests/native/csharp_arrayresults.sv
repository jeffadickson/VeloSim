// Elements of two-dimensional arrays, packed rows and queues that functions return; itoa and the like take an integer.
module plain; typedef logic [3:0] mat_t [2][3]; typedef logic [1:0][3:0] pk_t [0:1]; typedef logic [1:0][3:0] q_t [$]; int n = 2;
  function automatic mat_t mat(input mat_t y); mat = y; mat[1][n] = 4'b1011; mat[0][1][2] = 1; $display("in %h %h", mat[1][2], mat[1][n-1]); endfunction
  function automatic pk_t pk(input int x); pk[1][0] = x; pk[0][1][3:2] = x; $display("in %h %h", pk[1], pk[0][1]); endfunction
  function automatic q_t qq(input int x); qq.push_back(x); qq.push_back(x+1); qq[1][1] = 4'h7; $display("in %h %h", qq[1], qq[1][0]); endfunction
  mat_t w; pk_t p; q_t q; bit done = 0; initial begin w = '{default: 0}; w = mat(w); $display("%h %h %h", w[0][1], w[1][0], w[1][2]); p = pk(3); $display("%h %h", p[0], p[1]); q = qq(4); $display("%h %h", q[0], q[1]); done = 1; end endmodule
module methods; typedef logic [3:0] mat_t [2][3]; typedef logic [1:0][3:0] pk_t [0:1]; typedef logic [1:0][3:0] q_t [$]; int n = 2;
  class c; static function mat_t mat(input mat_t y); mat = y; mat[1][n] = 4'b1011; mat[0][1][2] = 1; $display("in %h %h", mat[1][2], mat[1][n-1]); endfunction
  virtual function pk_t pk(input int x); pk[1][0] = x; pk[0][1][3:2] = x; $display("in %h %h", pk[1], pk[0][1]); endfunction
  function q_t qq(input int x, input q_t z); qq.push_back(x); qq.push_back(x+1); qq[1][1] = 4'h7; z[0][1] = 5; $display("in %h %h %h", qq[1], qq[1][0], z[0][1:1]); endfunction endclass
  mat_t w; pk_t p; q_t q; c o; bit done = 0; initial begin o = new; w = '{default: 0}; w = c::mat(w); $display("%h %h %h", w[0][1], w[1][0], w[1][2]); p = o.pk(3); $display("%h %h", p[0], p[1]); q.push_back(0); q = o.qq(4, q); $display("%h %h", q[0], q[1]); done = 1; end endmodule
module texts; logic [7:0] n = 5; string s; int k = -3; logic [40:0] w = 41'h1ffffffffff; bit done = 0; initial begin s.itoa(-n - 1); $display("%s", s); s.itoa(k); $display("%s", s); s.itoa(w); $display("%s", s); s.hextoa(k); $display("%s", s); s.hextoa(w); $display("%s", s); s.bintoa(-n); $display("%s", s); s.realtoa(n); $display("%s", s); s.realtoa(2.5); $display("%s", s); s.itoa(1.6); $display("%s", s); done = 1; end endmodule
module t;
  plain a();
  methods b();
  texts c();
  initial #1 begin
    if (!a.done || !b.done || !c.done) $display("not all ran");
    $finish;
  end
endmodule
