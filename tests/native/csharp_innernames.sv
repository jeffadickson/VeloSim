// An instance with the name of a scope around it: the inner one is meant.
interface bus2; logic [7:0] d; int q[$]; modport mp(input d); function int twice(); return 2 * d; endfunction task put(int x); d = 8'(x); endtask endinterface
class C; virtual bus2 v; function new(virtual bus2 v); this.v = v; endfunction endclass
module inner(bus2 p, bus2.mp r); initial #2 $display("%0d %0d", p.d, r.d); endmodule
module leaf; int d = 3; endmodule
module second; bus2 b(); bus2 a[2](); virtual bus2 v; C c; leaf second(); inner i(b, b.mp); inner a1(a[1], a[1]);
  initial begin b.d = 5; a[1].d = 8; b.q = '{1, 2}; #1 $display("%0d %h %p %0d", b.d, b.d, b.q, b.twice()); $display("%0d %0d", b.d + 1, second.d); b.put(9); v = b; $display("%0d %0d", v.d, v.twice()); c = new(b); $display("%0d", c.v.d); v = a[1]; $display("%0d %0d", v.d, a[1].d); end
endmodule
module t; second b(); second second(); second a(); initial #5 begin $display("%0d %0d %0d", b.b.d, second.second.d, a.a[1].d); $finish; end endmodule
