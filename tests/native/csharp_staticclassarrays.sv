// Static arrays, queues and maps of a class, with start values that need calls and other fields
module t;
  typedef enum {A, B, C} e;
  int seen = 3;
  function automatic int twice(int x); return 2 * x; endfunction
  class base; static int count = 4; static int N[2] = '{twice(count), 5}; static int down[3:1] = '{1, 2, 3}; endclass
  class c extends base;
    static string S[2] = '{"x", "y"}; static real R[3] = '{1.5, 2, -3}; static int q[$] = '{4, 5, 6}; static int d[] = '{7, 8};
    static int m[string] = '{"a": 5, "b": twice(6)}; static string names[int] = '{1: "one", default: "none"};
    static const int G[2][3] = '{'{1, 2, 3}, '{4, 5, 6}}; static e L[2] = '{B, C}; static bit [70:0] W[2] = '{71'h7_0000_0000_0000_0001, 9};
    static c made[2]; static int copy[2] = N; static int many[4] = '{default: 9}; static int same[$] = {q, 1}; static logic [3:0] n[2] = '{17, 3};
    static int rep[4] = '{2{1, 2}};
    int own[2] = '{3, 4};
    function string f(int i); return S[i]; endfunction
    static function void bump(); N[0]++; q.push_back(q.size()); m["a"]++; S[1] = {S[1], "!"}; endfunction
  endclass
  c o, p;
  initial begin
    $display("%p %p %p %p", c::N, c::S, c::R, c::q); $display("%p %p %p", c::d, c::m, c::G[1]); $display("%s %s %p", c::names[1], c::names[7], c::L[1]);
    $display("%h %0d %p %p %p", c::W[0], c::W[1], c::copy, c::many, c::same); $display("%p %p %0d %0d", c::rep, c::n, c::down[3], c::down[1]);
    o = new; p = new; c::bump(); c::bump(); o.N[1] = 8; p.own[0] = 1;
    $display("%s %p %p %p %p %p", o.f(1), p.N, p.q, p.m, o.own, p.own); $display("%0d", c::made[0] == null); foreach (c::G[i, j]) $write("%0d ", c::G[i][j]); $display;
    $finish;
  end
endmodule
