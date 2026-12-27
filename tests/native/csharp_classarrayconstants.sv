// Constant arrays of a class, used inside and outside
package pk; class k; localparam int T[3] = '{1, 2, 3}; localparam string N[2] = '{"p", "q"}; static int U[2] = '{8, 9}; endclass endpackage
module t;
  typedef enum {A, B, C} e; typedef struct {int a; string b;} r;
  class c;
    localparam int N[2] = '{4, 5}, K = 3; localparam int M[2][3] = '{'{1, 2, 3}, '{4, 5, 6}}; localparam string S[2] = '{"x", "y"}; localparam real R[2] = '{1.5, 2};
    localparam e L[2] = '{C, B}; localparam r Q[2] = '{'{1, "one"}, '{2, "two"}}; localparam int SUM = N[0] + M[1][2]; localparam int W[$] = '{7, 8}; localparam int F[string] = '{"a": 1};
    localparam bit [7:0] Z[4] = '{default: 8'hA5}; parameter shortint P[2] = '{-1, 1};
    int own[N[0]];
    function int f(int i); return N[i] + M[1][i] + K + P[i]; endfunction
    function string g(int i); return {S[i], L[i].name(), Q[i].b}; endfunction
    static function real h(int i); return R[i]; endfunction
  endclass
  class d extends c; function int both(); return N.sum() + W.size(); endfunction endclass
  c o; d p; int one = 1;
  initial begin
    o = new; p = new;
    $display("%0d %0d %s %s %f %0d %0d", o.f(0), o.f(one), o.g(0), o.g(one), c::h(one), p.both(), $size(o.own));
    $display("%p %p %p %p %p %p", c::N, c::M, c::S, c::R, c::W, c::F); $display("%0d %0d %p %h %0d %0d", c::SUM, c::K, c::L[one], c::Z[one], c::P[0], c::Q[one].a);
    foreach (c::N[i]) $write("%0d ", c::N[i]); foreach (c::M[i, j]) $write("%0d ", c::M[i][j]); foreach (c::S[i]) $write("%s ", c::S[i]); $display;
    $display("%0d %0d %0d %s %0d", pk::k::T[2], pk::k::T[one], pk::k::T.sum(), pk::k::N[one], pk::k::U[one]); $display("%0d %0d", o.N[1], p.M[1][one]);
    $finish;
  end
endmodule
