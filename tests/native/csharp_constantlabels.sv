// Text made of constants: labels of enumerations, records, and calls with constant arguments
package pk;
  typedef enum logic [2:0] {RED = 1, GREEN = 3, BLUE = 6} colour; localparam colour SKY = BLUE;
  typedef struct {int a; colour b;} pair; localparam pair Q = '{7, GREEN};
endpackage
module sub #(parameter pk::pair G = '{1, pk::RED}, parameter string S = $sformatf("%p", G.b)) ();
  initial #1 $display("%p %0d %p %s %s", G, G.a, G.b, G.b.name(), S);
endmodule
module t;
  typedef enum {A, B = 5, C} e; typedef enum bit signed [3:0] {M = -2, Z = 0} s4;
  typedef struct packed {e k; logic [3:0] n;} packed_pair;
  localparam e P = C; localparam e L[3] = '{C, A, B}; localparam packed_pair R = '{B, 3};
  function automatic e fixed(); return B; endfunction
  function automatic e pick(int k); return e'(k); endfunction
  function automatic string inner(int k); e v; v = e'(k); return $sformatf("<%p>", v); endfunction
  localparam string S = $sformatf("%p %p %p %p %p", fixed(), P, pk::RED, pk::SKY, M);
  localparam string T = $sformatf("%p %p %0d", e'(5), e'(4), e'(5)), U = inner(6);
  int one = 1; pk::pair v;
  sub #(.G('{5, pk::BLUE})) i1(); sub #(pk::Q) i2(); sub i3();
  initial begin
    $display("%s|%s|%s", S, T, U);
    $display("%b%b%b%b", $sformatf("%p", B) == "B", $sformatf("%p", P) == "C", $sformatf("%p", P) == "6", $sformatf("%p", fixed()) == "B");
    $display("%b%b", {$sformatf("%p", fixed()), "x"} == "Bx", pick(5).name() == "B");
    $display("%p %p %p %0d %s %s", L[one], R.k, R.n, R.k + 1, R.k.name(), R.k.next().name());
    v = pk::Q; $display("%p %p %b", pk::Q, v, {$sformatf("%p", pk::Q), "."} == {$sformatf("%p", v), "."});
    case (fixed().name()) "B": $display("labelled"); default: $display("wrong"); endcase
    #2 $finish;
  end
endmodule
