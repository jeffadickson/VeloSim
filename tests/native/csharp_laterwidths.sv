`timescale 1ns/100ps
// $bits of signals in later instances, of elements of queues and of results, as the range of a vector.
package p; function automatic logic [8:0] g(int x); return x; endfunction typedef struct packed {logic [3:0] a; logic [6:0] b;} s_t; function automatic s_t st(); return '0; endfunction endpackage
function int id(int x); return x; endfunction
module sub #(parameter int W = 5, parameter type T = int)(input logic [W-1:0] a, b, input logic signed [3:0][W:0] c, output bit d [2][3], input int e);
  logic [2*W-1:0] inner; wire [6:0] w, x[4]; typedef logic [8:0] nine; nine n; byte q;
  deep #(W+1) dd(.*);
endmodule
module deep #(parameter V = 3)(); logic [V-1:0][1:0] z; endmodule
module t;
  first a(); second b();
  initial #2 $finish;
endmodule
module first;
  int q[$], dq[]; logic [6:0] s7[$]; logic [4:0] am[string]; string sq[$]; int cyc = 0;
  logic [$bits(u.a)-1:0] a, b; logic [$bits(u.c)-1:0] c; logic [$bits(u.inner):0] i; logic [$bits(u.x)-1:0] x; logic [$bits(u.dd.z)-1:0] z;
  logic [$bits(u2.b)-1:0] b2; logic [$bits(u.d)-1:0] d; logic [$bits(u.q)-1:0] bq;
  logic [$bits(q[0])-1:0] l0; logic [$bits(s7[cyc])-1:0] l1; logic [$bits(dq[1])-1:0] l2; logic [$bits(q[0]*cyc)-1:0] l3; logic [$bits(am["a"])-1:0] l4; logic [$bits({s7[0], 1'b0})-1:0] l5;
  bit dd[2][3];
  sub #(12) u(.a(a), .b(b), .c(c), .d(dd), .e(3));
  sub u2(.a('0), .b(b2), .c('0), .d(), .e(3));
  initial begin #1 $display("%0d %0d %0d %0d %0d %0d %0d %0d %0d", $bits(a), $bits(b), $bits(c), $bits(i), $bits(x), $bits(z), $bits(b2), $bits(d), $bits(bq));
    $display("%0d %0d %0d %0d %0d %0d", $bits(l0), $bits(l1), $bits(l2), $bits(l3), $bits(l4), $bits(l5)); end
endmodule
module second;
  int cyc = 0; logic [4:0] k;
  function automatic logic [5:0] f(input int x); return x; endfunction
  function automatic bit [1:0][2:0] r2(input int x); return x; endfunction
  logic [$bits(id(cyc))-1:0] a; logic [$bits(f(cyc))-1:0] b; logic [$bits(p::g(cyc))-1:0] c; logic [$bits(p::st())-1:0] d; logic [$bits(r2(cyc))-1:0] e;
  logic [$bits($signed(k))-1:0] h; logic [$bits(f(cyc)+k)-1:0] i; logic [$bits({f(cyc),k})-1:0] j; logic [$bits($time)-1:0] l; logic [$bits($urandom)-1:0] m; logic [$bits($countones(k))-1:0] n; logic [$bits(cyc ? k : 9'(k))-1:0] o;
  initial begin #1.5 $display("%0d %0d %0d %0d %0d", $bits(a), $bits(b), $bits(c), $bits(d), $bits(e));
   $display("%0d %0d %0d %0d %0d %0d %0d", $bits(h), $bits(i), $bits(j), $bits(l), $bits(m), $bits(n), $bits(o)); end
endmodule
