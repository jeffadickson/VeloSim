// %p prints the label of an enumeration wherever the value comes from: arguments of every direction, results, parameters,
// elements of arrays, and members of records.
package enumargs_types;
  typedef enum logic [1:0] {A = 2'h3, B = 2'h1, C = 2'h2} e_t;
  typedef struct {e_t e; int n;} record_t;
  typedef struct packed {e_t e; logic [3:0] n;} packed_t;
  int bad = 0, seen = 0;
  function automatic void want(string expected, string got); seen++; if (expected != got) begin bad++; $display("%s instead of %s", got, expected); end endfunction
endpackage
module enumargs_part #(parameter enumargs_types::e_t P = enumargs_types::A, string L = "A") ();
  import enumargs_types::*;
  initial #1 want(L, $sformatf("%p", P));
endmodule
module enumargs;
  import enumargs_types::*;
  typedef e_t four_t [2]; typedef e_t list_t [$]; typedef e_t map_t [int]; typedef e_t table_t [2][2]; typedef e_t [1:0] pair_t; typedef enum bit signed [7:0] {N = -3, P = 5} signed_t;
  e_t v = B, w; record_t s = '{C, 4}; packed_t p = '{A, 3}; four_t arr = '{B, C}; list_t q = '{A, B}; map_t map = '{1: C}; table_t two = '{'{A, B}, '{C, A}};
  function automatic e_t same(input e_t a); return a; endfunction
  function automatic e_t named(input int k); named = C; want("C", $sformatf("%p", named)); endfunction
  function automatic void pairs(input pair_t a, input pair_t b [2]); int i = 1; want("C B 1 B A", $sformatf("%p %p %p %p %p", a[1], a[0], a[0][1:0], b[1][0], b[i][i])); endfunction
  localparam e_t LP = C, LF = same(C);
  enumargs_part #(same(B), "B") u (); enumargs_part #(C, "C") x (); enumargs_part y ();
  function automatic int in(input e_t a, string l); want(l, $sformatf("%p", a)); want(l, $sformatf("%0p", a)); return 0; endfunction
  function automatic void both(inout e_t a, output e_t b); want("B", $sformatf("%p", a)); a = a.next(); b = A; want("C A", $sformatf("%p %p", a, b)); endfunction
  function automatic void refs(ref e_t a, const ref e_t b); want("C A", $sformatf("%p %p", a, b)); a = B; want("B", $sformatf("%p", a)); endfunction
  function automatic void members(input record_t a, input packed_t b, input four_t c, input list_t d, input map_t e, input table_t f, ref record_t g, ref list_t h);
    int i = 1;
    want("C A C C", $sformatf("%p %p %p %p", a.e, b.e, g.e, c[1])); want("A C C B", $sformatf("%p %p %p %p", d[0], e[1], f[1][0], h[1]));
    want("C B C A", $sformatf("%p %p %p %p", c[i], d[i], e[i], f[i][i])); want("1 0", $sformatf("%p %p", c[1][1], c[1][0]));
  endfunction
  function int fixed(input e_t a); want("B", $sformatf("%p", a)); return 1; endfunction
  task automatic waits(input e_t a, inout e_t b, output e_t c); c = B; #1 want("C A B", $sformatf("%p %p %p", a, b, c)); b = C; endtask
  task forks(input e_t a); #1 fork want("A", $sformatf("%p", a)); join endtask
  class holder #(type T = int);
    e_t m = C; T x;
    function new(e_t a = B); m = a; want(a == B ? "B" : "A", $sformatf("%p", a)); endfunction
    function void go(input e_t a, T b); want("C B A", $sformatf("%p %p %p", a, b, m)); x = b; endfunction
    task slow(input e_t a); #1 want("C B", $sformatf("%p %p", a, x)); endtask
    static function e_t both(e_t a); want("B", $sformatf("%p", a)); return a; endfunction
  endclass
  holder #(e_t) k; pair_t pair = {C, B}, two_pairs [2]; signed_t [1:0] sg = {N, P};
  initial begin
    void'(in(C, "C")); void'(in(v, "B")); want("0", $sformatf("%p", e_t'(w & 0))); both(v, w); refs(v, w); want("B A", $sformatf("%p %p", v, w));
    want("A B C", $sformatf("%p %p %p", same(A), same(v), same(e_t'(v + 1)))); want("C C", $sformatf("%p %p", LP, LF)); void'(named(1));
    want("C A C C", $sformatf("%p %p %p %p", arr[1], q[0], map[1], two[1][0])); foreach (arr[i]) want(i ? "C" : "B", $sformatf("%p", arr[i]));
    members(s, p, arr, q, map, two, s, q); void'(fixed(B)); waits(C, w, v); want("C B", $sformatf("%p %p", w, v)); forks(A);
    two_pairs[1] = {A, B}; pairs(pair, two_pairs); want("N P -3", $sformatf("%p %p %0d", sg[1], sg[0], sg[1]));
    k = new; k = new(A); k.go(C, B); k.slow(C); w = holder#(int)::both(B); want("A", $sformatf("%p", q.pop_front())); want("B", $sformatf("%p", q.pop_back()));
    #1 if (bad == 0) $display("ENUMARGS_OK %0d", seen);
    $finish;
  end
endmodule
