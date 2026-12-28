// The body of a constant function means the names where it is declared, not those where it is called.
package p; parameter int W = 12; parameter real R = 2.5; parameter string S = "p"; function automatic int f(int x); return W + x; endfunction function automatic real g(int x); return R * x; endfunction function automatic string s(int x); return {S, "!"}; endfunction function automatic logic [W-1:0] v(int x); logic [W-1:0] l; l = '1; return l; endfunction function automatic int d(int x = W); return x; endfunction endpackage
module t #(parameter int W = 5, parameter real R = 1.5, parameter string S = "m"); import p::f; import p::g; import p::s; import p::v; import p::d; int r = 0;
  function automatic int m(int x); return W + x; endfunction
  function automatic real mr(int x); return R + x; endfunction
  function automatic string ms(int x); return {S, "?"}; endfunction
  function automatic int md(int x = W); return x; endfunction
  localparam A = f(1), D = d(); localparam logic [31:0] V = v(0); localparam real B = g(2); localparam string C = s(0);
  initial begin $display("%0d %0d %0d %f %s", A, D, V, B, C); $display("%0d %0d %0d %f %s", f(1), d(), v(0), g(2), s(0)); $display("%0d %0d %0d %f %s", f(r+1), d(), v(r), g(r+2), s(r));
   begin localparam int W = 7; localparam real R = 9.5; localparam string S = "b"; localparam E = m(1), Q = md(); localparam real G = mr(0); localparam string H = ms(0); logic [m(1)-1:0] z; $display("%0d %0d %f %s %0d", E, Q, G, H, $bits(z)); $display("%0d %0d %f %s", m(1), md(), mr(0), ms(0)); $display("%0d %0d %f %s", m(r+1), md(), mr(r), ms(r)); end #2 $finish; end
  if (1) begin : g1 localparam int W = 8; localparam E = m(1); logic [m(0)-1:0] z; initial #1 $display("g %0d %0d %0d", E, m(1), $bits(z)); end
endmodule
