// An item {n{x}} of a pattern or of an unpacked concatenation is one vector or text, so one element
// (IEEE 1800-2023 10.9.1, 10.10.3). Only '{n{x}} repeats elements.
module csharp_elementrepeats;
  typedef struct {int a; string b;} rec;
  logic [7:0] q[$], d[], v = 8'h5a, m[2][$], f[3], g[2][2];
  int i[$];
  string s[$], t[2];
  rec r[$];
  logic [99:0] w[$];
  initial begin
    q = '{1, {5{v}}}; d = '{{5{v}}, 3}; i = '{{2{v}}}; $display("%p %p %p", q, d, i);
    q = {1, {5{v}}}; i = {{2{v}}, 1}; $display("%p %p %b %b", q, i, q == '{1, {5{v}}}, i == '{16'h5a5a, 1});
    q = '{{v, v}, 4}; m[1] = '{{3{v}}, 1}; $display("%p %p", q, m);
    s = '{{2{"ab"}}, "c"}; t = '{{3{"x"}}, {"y", "z"}}; $display("%p %p", s, t);
    f = '{{2{v}}, 1, {3{4'h2}}}; g = '{'{{2{v}}, 1}, '{2{{2{4'h3}}}}}; $display("%p %p", f, g);
    q = '{3{{2{v}}}}; d = '{2{v}}; $display("%p %p", q, d);
    q.push_back({2{v}}); q = {q, {4{v}}}; $display("%p", q);
    r = '{'{{2{v}}, {2{"k"}}}, '{1, "l"}}; $display("%p", r);
    w = '{{12{v}}, {25{4'h1}}, 5}; $display("%p", w);
    $finish;
  end
endmodule
