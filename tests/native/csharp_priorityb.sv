// Verifies forward array/named/default calls, $unit globals, multi-var for-loop
// type inheritance, %m scope stripping, ->/<-> short-circuiting, $isunbounded, and unbounded inside.
int unit_calls = 0;
supply1 unit_hi;
parameter int U_UNB = $;

package P;
  parameter int PKG_UNB = $;
  class C;
    static function string sname();
      return $sformatf("p %m");
    endfunction
    function string aname();
      return $sformatf("p %m");
    endfunction
  endclass
endpackage

class Foo;
  static int x;
  static function int get_x();
    return x;
  endfunction
  function new();
    unit_calls |= 1;
  endfunction
endclass

function automatic logic calc_y();
  return 1'b1;
endfunction

function int mult2(int x = Foo::get_x());
  return 2 * x;
endfunction

function automatic int f_named(int j = 1, int s = 0);
  return (j << 16) | s;
endfunction

function automatic int f_side();
  unit_calls += 16;
  return 1;
endfunction

module t;
  parameter int UNB = $;
  localparam int UNB2 = $;
  localparam int SIX = 6;

  // Forward call in module declaration before make_seq is defined below.
  typedef int int_q_t[$];
  int mod_q[$] = make_seq(.n(3), .bias(10));

  function automatic int_q_t make_seq(int n = 2, int bias = 0);
    int_q_t q;
    for (int i = 0; i < n; i++) q.push_back(bias + i);
    return q;
  endfunction

  Foo foo_h;
  P::C pc;
  string sm;
  int sum;
  int v;

  initial begin
    if (unit_hi !== 1'b1) $stop;
    foo_h = new;
    if (unit_calls !== 1) $stop;

    if (mod_q.size() !== 3 || mod_q[0] !== 10 || mod_q[2] !== 12) $stop;

    // Named, empty-hole, reordered, and dynamic default call arguments
    if (f_named(.j(2), .s(1)) !== 32'h0002_0001) $stop;
    if (f_named(.s(1)) !== 32'h0001_0001) $stop;
    if (f_named(, 1) !== 32'h0001_0001) $stop;
    if (f_named(.s(), .j()) !== 32'h0001_0000) $stop;
    if (mult2() !== 0) $stop;
    Foo::x = 30;
    if (mult2() !== 60) $stop;
    if (calc_y() !== 1'b1) $stop;

    // Comma-separated multi-variable for-loop inherits signed 32-bit int
    sum = 0;
    for (int a = -1, b = 1; a < 2; a = a + 1, b = b + 2) begin
      sum += a + b;
    end
    if (sum !== (0 + 3 + 6)) $stop;

    // %m strips package/module :: prefix
    pc = new;
    sm = P::C::sname();
    if (sm != "p top.P.C.sname") $stop;
    sm = pc.aname();
    if (sm != "p top.P.C.aname") $stop;

    // Implication short-circuiting and equivalence
    if ((1'b0 -> f_side()) !== 1'b1) $stop;
    if (unit_calls !== 1) $stop;
    if ((1'b1 -> 1'b0) !== 1'b0) $stop;
    if ((1'b0 <-> 1'b0) !== 1'b1) $stop;
    if ((1'b1 <-> 1'b0) !== 1'b0) $stop;

    // $isunbounded and unbounded inside with side-effect once-eval
    if ($bits($isunbounded(0)) !== 1) $stop;
    if ($isunbounded(0) !== 1'b0 || $isunbounded(SIX) !== 1'b0) $stop;
    if ($isunbounded($) !== 1'b1 || $isunbounded(UNB) !== 1'b1 ||
        $isunbounded(UNB2) !== 1'b1 || $isunbounded(U_UNB) !== 1'b1 ||
        $isunbounded(P::PKG_UNB) !== 1'b1) $stop;

    v = 49;
    if (!(++v inside {[$ : 100]})) $stop;
    if (v !== 50) $stop;
    if (!(-10 inside {[$ : -5], [10 : $]})) $stop;
    if (0 inside {[$ : -5], [10 : $]}) $stop;
    if (!(999 inside {[$ : $]})) $stop;

    $write("PRIORITYB_OK\n");
    $finish;
  end
endmodule
