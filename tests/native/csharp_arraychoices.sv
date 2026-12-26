// Conditional, repeated and keyed patterns for whole arrays in assignments, arguments and results.
typedef logic [3:0][8:0] r4_zzi; typedef struct packed {logic [2:0] f0; logic [1:0][3:0] f1;} rec_zzi; typedef struct {rec_zzi f0; logic [1:0][16:0] f1;} um_zzi; typedef um_zzi ua_zzi[0:1];
interface bi_zzi; r4_zzi x; rec_zzi y; ua_zzi z; endinterface
module t_zzi; int k = 5; logic s = 1; bi_zzi i(); virtual bi_zzi v = i; ua_zzi u; r4_zzi l;
 class c_zzi; r4_zzi x; ua_zzi z; endclass  c_zzi o = new;
 initial #0 begin
   v.x = '{4{k}}; $display("%h", i.x); i.x = '{4{k + 1}}; $display("%h", i.x); o.x = '{4{k}}; $display("%h", o.x); l = '{4{k}};  $display("%h", l);
   v.x = '{2{k, 3}}; $display("%h", i.x); 
   v.y.f1 = '{2{k}}; $display("%h", i.y);
   u = s ? '{'{11'(k), '{1: k, 0: 3}}, '{'{1, '{2{k}}}, '{4, 5}}} : '{2{'{f0: 1, f1: '{0: k, 1: 1}}}}; $display("%h %h %h %h", u[0].f0, u[0].f1, u[1].f0, u[1].f1);
   u = !s ? '{'{11'(k), '{1: k, 0: 3}}, '{'{1, '{2{k}}}, '{4, 5}}} : '{2{'{f0: 1, f1: '{0: k, 1: 1}}}}; $display("%h %h %h %h", u[0].f0, u[0].f1, u[1].f0, u[1].f1);
   u = '{2{'{f0: 1, f1: '{0: k, 1: 1}}}}; $display("%h %h %h %h", u[0].f0, u[0].f1, u[1].f0, u[1].f1);
   u = '{'{11'(k), '{1: k, 0: 3}}, '{'{1, '{2{k}}}, '{4, 5}}}; $display("%h %h %h %h", u[0].f0, u[0].f1, u[1].f0, u[1].f1);
   u[1] = s ? '{11'(k), '{1: k, 0: 3}} : '{'{1, '{2{k}}}, '{4, 5}}; $display("%h %h %h %h", u[0].f0, u[0].f1, u[1].f0, u[1].f1);
   v.z = '{'{11'(k), '{1: k, 0: 3}}, '{'{1, '{2{k}}}, '{4, 5}}};  $display("%h %h %h %h", i.z[0].f0, i.z[0].f1, i.z[1].f0, i.z[1].f1);
   o.z = '{'{11'(k), '{1: k, 0: 3}}, '{'{1, '{2{k}}}, '{4, 5}}};  $display("%h %h %h %h", o.z[0].f0, o.z[0].f1, o.z[1].f0, o.z[1].f1);
 end endmodule
module t_zzi3; typedef struct {logic [2:0] a; logic [16:0] b;} um_zzi3; typedef um_zzi3 ua_zzi3[0:1]; ua_zzi3 u, w; logic s = 1; int k = 5; logic [8:0] p[1:0]; int q[2][2];
 initial #20 begin
  u = s ? '{'{1, 2}, '{3, 4}} : '{2{'{5, k}}}; $display("%p", u);
  u = !s ? '{'{1, 2}, '{3, 4}} : '{2{'{5, k}}}; $display("%p", u);
  w = s ? u : '{'{1, 2}, '{3, 4}}; $display("%p", w);
  p = s ? '{1, 2} : '{3, 4}; $display("%p", p);
  p = !s ? '{1, 2} : '{p[0], p[1]}; $display("%h %h", p[1], p[0]);
  q = s ? '{'{1, 2}, '{3, 4}} : '{'{0, 0}, '{k, 4}}; $display("%h %h %h %h", q[0][0], q[0][1], q[1][0], q[1][1]);
 end endmodule
module t_zzi4; typedef struct {logic [2:0] a; logic [16:0] b;} um_zzi4; typedef struct packed {logic [2:0] a; logic [16:0] b;} pk_zzi4; typedef um_zzi4 ua_zzi4[0:1]; ua_zzi4 u, w; pk_zzi4 p [1:0], q[3]; logic s = 1; int k = 5; logic [1:0][8:0] r [2]; pk_zzi4 m[2][2]; int g[2:0];
 assign u = s ? '{'{1, k}, '{3, 4}} : '{2{'{5, k}}};
 assign w = s ? '{default: '{b: 1, a: k}} : k > 5 ? u : '{'{b: 3, a: 1}, '{3, 4}};
 assign p = s ? '{'{1, k}, '{3, 4}} : '{2{'{b: 5, a: k}}};
 assign r = s ? '{'{1, k}, '{3, 4}} : '{2{'{5, k}}};
 assign g = s ? '{1, 2, 3} : '{default: k};
 initial #40 begin repeat (2) begin #1 
  $display("%p %p %p", u, w, p[1]); $display("%h %h %h %h %h %h", p[0], r[0], r[1], g[0], g[1], g[2]);
  q = s ? '{default: '{b: 1, a: k}} : '{0: '{1, 2}, 1: '{3, 4}, 2: '{b: 6, a: 7}}; $display("%h %h %h", q[0], q[1], q[2]);
  m = s ? '{'{'{1, 2}, '{3, 4}}, '{2{'{b: 6, a: k}}}} : '{default: '{default: '{b: 6, a: 7}}}; $display("%h %h %h %h", m[0][0], m[0][1], m[1][0], m[1][1]);
  m[1] = !s ? '{'{1, 2}, '{3, 4}} : '{default: '{b: 6, a: 2}}; $display("%h %h %h %h", m[0][0], m[0][1], m[1][0], m[1][1]);
  s = 0; k = 6; end end endmodule
typedef bit [3:0] ty10 [4:1];
class cp14_zzla; virtual bp13_zzla v; function ty10 id(); return v.id('{4{3'sh3}}); endfunction function ty10 ie(); return v.id('{4{2}}); endfunction function int ig(); ty10 r; r = v.id('{1, 2, 3, 4}); return r[4]; endfunction endclass
interface bp13_zzla; ty10 x; logic [4:0][7:0] y; logic [1:0][2:0][3:0] z [2]; function ty10 id(input ty10 a); return a; endfunction endinterface
module t_zzla; bp13_zzla i(); virtual bp13_zzla v; cp14_zzla o; ty10 r; initial #60 begin o = new; o.v = i; v = i; r = o.id(); $display("%h %h", r[1], r[4]); r = o.ie(); $display("%h %h %0d", r[1], r[4], o.ig());
 $display("%0d %0d %0d %0d %0d %0d %0d", $bits(i.x), $bits(i.x[1]), $bits(i.y[1]), $bits(i.z[1]), $bits(i.z[1][0]), $bits(i.z[1][0][2]), $bits(i.y[2:1]));
 $display("%0d %0d %0d %0d %0d %0d %0d", $bits(v.x), $bits(v.x[1]), $bits(v.y[1]), $bits(v.z[1]), $bits(v.z[1][0]), $bits(v.z[1][0][2]), $bits(v.y[2:1])); $display("%0d %0d %0d %0d", $bits(v.y), $bits(v.z), $bits(i.y), $bits(i.z)); end endmodule
typedef bit [3:0] tyb [4:1]; typedef int ti_zzlb[2][2];
interface bp13_zzlb; function tyb id(input tyb a); return a; endfunction endinterface
module t_zzlb; bp13_zzlb i(); virtual bp13_zzlb v; tyb r; int s = 1; function automatic tyb id(input tyb a); return a; endfunction function automatic int sum(input ti_zzlb a); return a[0][0] * 1000 + a[0][1] * 100 + a[1][0] * 10 + a[1][1]; endfunction
 function automatic tyb one(input tyb a = '{4{3}}); return id('{4{a[2]}}); endfunction
 initial #80 begin v = i; r = id('{4{2}}); $display("%h %h", r[1], r[4]); r = v.id('{2{5, 6}}); $display("%h %h", r[1], r[4]); r = i.id('{4{2}}); $display("%h %h", r[1], r[4]); 
 r = id('{default: 7}); $display("%h %h", r[1], r[4]); r = v.id('{default: 7}); $display("%h %h", r[1], r[4]);
 r = v.id('{1: 3, default: 7}); $display("%h %h", r[1], r[4]); $display("%0d", sum('{2{'{1, 2}}})); $display("%0d", sum('{'{2{3}}, '{1, 2}})); r = one(); $display("%h %h", r[1], r[4]);
 r = id(s ? '{4{2}} : '{1, 2, 3, 4}); $display("%h %h", r[1], r[4]); end endmodule
typedef struct packed {logic [2:0] a; logic [16:0] b;} rec_zzrf; typedef rec_zzrf ra_zzrf[0:1]; typedef logic [70:0] wa_zzrf[3:0];
interface bi_zzrf; function ra_zzrf f(input ra_zzrf x); ra_zzrf r; r[0] = x[1]; r[1] = x[0]; return r; endfunction
 function wa_zzrf g(input int k); wa_zzrf r; foreach (r[i]) r[i] = {71{1'b1}} >> (i * k); return r; endfunction endinterface
class c_zzrf; virtual bi_zzrf v; function ra_zzrf f(input int k); return v.f('{'{1, k}, '{2, 7}}); endfunction function wa_zzrf g(input int k); return v.g(k); endfunction
 function ra_zzrf h(input int k); return f(k + 1); endfunction static function wa_zzrf s(virtual bi_zzrf v, int k); return v.g(k); endfunction endclass
module t_zzrf; bi_zzrf i(); ra_zzrf r; wa_zzrf w; c_zzrf o; function automatic ra_zzrf p(input int k); return i.f('{'{k, 1}, '{3, 4}}); endfunction function automatic ra_zzrf q(input int k); return p(k + 2); endfunction
 initial #100 begin o = new; o.v = i; r = o.f(5); $display("%h %h", r[0], r[1]); r = o.h(5); $display("%h %h", r[0], r[1]); w = o.g(3); $display("%h %h %h %h", w[0], w[1], w[2], w[3]);
  w = c_zzrf::s(i, 9); $display("%h %h %h %h", w[0], w[1], w[2], w[3]); r = p(1); $display("%h %h", r[0], r[1]); r = q(1); $display("%h %h", r[0], r[1]); end endmodule
module t_zzh; typedef struct packed {logic [2:0] f0; logic [32:0] f1;} rec_zzh; rec_zzh r[2]; rec_zzh q[2][2];
initial #120 begin r='{default:1}; $display("%h %h", r[0], r[1]); r='{0:'{1,2}, default:1}; $display("%h %h", r[0], r[1]); q='{default:1};  $display("%h", q[1][1]); q[1]='{default:1};  $display("%h", q[1][1]); end endmodule
module t; t_zzi zzi(); t_zzi3 zzi3(); t_zzi4 zzi4(); t_zzla zzla(); t_zzlb zzlb(); t_zzrf zzrf(); t_zzh zzh(); initial #140 $finish; endmodule
