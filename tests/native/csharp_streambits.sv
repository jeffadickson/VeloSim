// $bits of values whose size changes, and streams over them in places that set no width.
module t;
  typedef struct { string s; int f[$]; bit [2:0] p; } r_t;
  class C; int m[$]; function int n(); return $bits(m); endfunction endclass
  r_t r; byte d[][], e[][]; int q[$], x[] = '{1, 2}, fx[2][3]; bit [128:0] w[$]; string s, qs[$]; logic [7:0] y; C c;
  initial begin
    r.s = "ab"; r.f = {1, 2}; s = "abc"; qs = {"a", "bc"}; y = 7;
    d = new[2]; d[0] = new[3]; d[1] = new[1]; c = new; c.m = {1, 2, 3}; q = {7};
    w = {129'h1_0000000c_00000005_0000002a_0000000b, 129'd6};
    $display("%0d %0d %0d %0d", $bits(d[0]), $bits(d), $bits(e), $bits(r));
    $display("%0d %0d %0d %0d", $bits(c.m), c.n(), $bits(fx), $bits(r.f));
    $display("%0d %0d %0d %0d", $bits(w[0]), $bits(q[0]), $bits(x), $bits(r.p));
    $display("%0d %0d %0d %0d", $bits(q), $bits(s), $bits(qs), $bits({>>{w}}));
    $display("%h %0d %b", {>>{q}}, {<<{q}}, {>>{q}});
    $display("%h", {>>{w}});
    $display("%h", {<<8{x}});
    $display("%b %b %b", {>>{q}} == y, y != {>>{q}}, {>>{q}} == {>>{w}});
    q = {12, 5, 42, 11};
    $display("%b %b", {>>{q}} == {>>{32'd12, 32'd5, 32'd42, 32'd11}}, {>>{q}} == {>>{32'd12, 32'd5, 32'd42, 32'd12}});
    #1 q = {};
    $display("%0d %b", $bits(q), {>>{q}} == 0);
    $display("STREAMBITS_OK");
    $finish;
  end
endmodule
