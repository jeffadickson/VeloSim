// Braces around one value make it unsigned, whatever kind of value it is (IEEE 1800-2023 11.8.1).
package pk_bracesigns; typedef logic signed [3:0] st_bracesigns; function automatic int fi(int a); return a; endfunction endpackage
interface ii_bracesigns; logic signed [3:0] s; endinterface
class C_bracesigns; logic signed [3:0] s; function logic signed [3:0] g(); return s; endfunction static function int h(); return -5; endfunction endclass
module t_bracesigns;
  import pk_bracesigns::*;
  logic [17:0] w = 18'h00ff; logic signed [3:0] s = -8, a[3], q[$]; logic [3:0] u=8; int i = 8; real r = -3.0; string str = "abc"; logic [23:0] big = 24'h800000;
  struct packed {logic signed [3:0] s; logic [3:0] u;} st0 = '{-8,8}; enum logic signed [3:0] {A=-8,B=1} e = A; ii_bracesigns vi(); virtual ii_bracesigns v; C_bracesigns c = new; byte bs = -5;
  typedef enum logic [3:0] {X=8} ue_bracesigns;
  initial #0 begin
    v = vi; #1 vi.s = -8; c.s = -8; a[1] = -8; q.push_back(-8);
    $display("a %h %h %h %h", 16'({4'($countones(w))}), 16'({4'($clog2(w))}), 16'({4'($bits(w)-10)}), 16'({4'($signed(u))}));
    $display("b %h %h %h %h", 16'({4'($rtoi(r))}), 16'({$signed(u)}), 16'({st_bracesigns'(i)}), 16'({signed'(u)}));
    $display("c %h %h %h %h", 16'({4'(fi(i))}), 16'({4'(C_bracesigns::h())}), 16'({c.g()}), 16'({4'(c.g())}));
    $display("d %h %h %h %h", 16'({st0.s}), 16'({4'(st0.s)}), 16'({e}), 16'({4'(e)}));
    $display("e %h %h %h %h", 16'({v.s}), 16'({4'(v.s)}), 16'({vi.s}), 16'({c.s}));
    $display("f %h %h %h %h", 16'({a[1]}), 16'({4'(a[1])}), 16'({q[0]}), 16'({4'(q[$])}));
    $display("g %h %h %h %h", 16'({byte'(i-16)}), 16'({byte'(bs)}), 16'({str[0]}), 16'({4'(q.size()+7)}));
    $display("h %h %h %h %h", 16'({4'(int'(r))}), 16'({4'(q.sum())}), 16'({q.sum()}), 16'({4'(str.len() + 6)}));
    $display("i %h %h %h %h", 40'({int'(r)}), 40'({$rtoi(r)}), 40'({C_bracesigns::h()}), 40'({fi(-3)}));
    $display("j %h %h %h %h", 40'({str.compare("b")}), 40'({$countones(w)-9}), 16'({4'(4'(s))}), 16'({4'(-i)}));
    $display("k %h %h %h %h", 16'({(4'(i))}), 16'({4'(w[0] ? i : 3)}), 16'({4'(s >>> 1)}), 16'({4'(e.num() + 6)}));
    $display("l %h %h %h", 16'({4'(e.next())}), 16'({e.first()}), 40'({str.atoi()-3}));
    $display("m %0d %0d %0d", {4'($countones(w))}, {4'(c.g())}, {c.g()} < 0);
    end
endmodule
module t_bracetexts;
  string s = "-5", h = "fffffffe", b = "a\303b"; class O_bracetexts; string t = "-7"; endclass O_bracetexts o = new; string q[$] = '{"-3"}; int i; longint l; real r; typedef struct {string t;} st_bracetexts; st_bracetexts z = '{"-9"};
  initial #20 begin
    l = s.atoi(); i = s.atoi(); r = s.atoi(); $display("%0d %0d %0.1f %0d %0d", l, i, r, s.atoi(), {s.atoi()});
    l = h.atohex(); $display("%0d %0d %h", l, h.atohex(), 40'({h.atohex()})); l = {h.atohex()}; $display("%0d", l);
    l = s.compare("a"); $display("%0d %b %b", l < 0, s.compare("a") < 0, s.icompare("Z") >= 0); $display("%h %h", 16'({b[1]}), 16'({b.getc(1)}));
    l = o.t.atoi() + q[0].atoi() + z.t.atoi(); $display("%0d %h %h %h", l, 40'({o.t.atoi()}), 40'({q[0].atoi()}), 40'({z.t.atoi()}));
    case (s.atoi()) -5: $display("yes"); default: $display("no"); endcase
    if (s.atoi() == -5 && s.atoi() / 2 == -2 && s.atoi() >>> 1 == -3) $display("ok %0d", s.atoi() * 3);
    end
endmodule
module t; t_bracesigns bracesigns(); t_bracetexts bracetexts(); initial #40 $finish; endmodule
