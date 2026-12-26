// Methods and characters of texts behind virtual interfaces, and structures that hold texts there.
interface it_vs; string s, t[2]; endinterface
module t_vs; it_vs i(); virtual it_vs v; string u; int n; initial #0 begin v = i; v.s = "Hey"; v.t[1] = "abc"; n = v.s.len(); $display("%0d %0d %0d", n, v.s.len(), i.s.len()); u = v.s.toupper(); $display("%s %s %s", u, v.s.substr(1, 2), i.s.tolower()); $display("%c %c %0d %0d", v.s.getc(1), v.s[0], v.s.atoi(), v.s.compare("Hey")); v.s.putc(0, "h"); $display("%s %0d %c", v.s, v.t[1].len(), v.t[1].getc(2)); v.s.itoa(77); v.t[0].hextoa(77); v.t[1].putc(1, "x"); $display("%s %s %s", v.s, i.t[0], i.t[1]); v.s[1] = "k"; $display("%s", v.s); end endmodule
interface it_vs1; string s, t[2]; string q[$]; endinterface
class c_vs1; string t[3]; endclass
module t_vs1; it_vs1 i(); virtual it_vs1 v; c_vs1 o; string z[2]; initial #20 begin o = new; v = i; v.s = "Hey"; v.t[1] = "abc"; i.s = {i.s, "a"}; i.t[0] = "u"; o.t[1] = "zz"; $display("%s %s %s %s", v.s, v.t[1], i.t[0], o.t[1]); z[1] = "abc"; z[1].putc(1, "x"); o.t[1].putc(0, "k"); i.t[0].putc(0, "r"); $display("%s %s %s", z[1], o.t[1], i.t[0]); end always @(i.s) $display("chg %s", i.s); always @(i.t[1]) $display("chg1"); endmodule
module t; t_vs vs(); t_vs1 vs1(); initial #40 $finish; endmodule
