// Arrays, queues and maps of real and shortreal: their methods, whole numbers stored in them, and %p.
module t_rs; class c_rs; real q[$]; shortreal s[$]; real qq[2][$]; endclass typedef struct {string n; shortreal s[$]; real q[$]; } st_rs; interface ii; endinterface
 real q[$], d[], w[$][$]; shortreal s[$], sd[]; shortreal qa[2][$]; real qb[2][$], qm[int][$]; c_rs o; st_rs r; int i; real x; shortreal y; function automatic real tot(real a[$]); tot = 0; foreach (a[i]) tot += a[i]; endfunction
 function automatic real tos(shortreal a[$]); tos = 0; foreach (a[i]) tos += a[i]; endfunction
 initial #0 begin i = 7; o = new; q.push_back(1); q.push_front(i); q.insert(1, 3); s.push_back(1); s.push_front(i); s.insert(1, 0.5); $display("%p %p", q, s);
 x = s.pop_front(); y = s.pop_back(); $display("%f %f", x, y); $display("%0d", int'(s[0] * 4)); i = q.pop_back() + s.pop_back(); $display("%0d", i);
 o.q.push_back(i); o.s.push_back(i); o.s.push_back(2.25); o.qq[1].push_back(i); $display("%p %p %p", o.q, o.s, o.qq); y = o.s.pop_back(); $display("%f", y); $display("%f", o.s.pop_back());
 r.s.push_back(i); r.s.push_back(0.5); r.q.push_front(i); $display("%p", r); y = r.s.pop_back(); $display("%f %f", y, r.s.pop_front() + 0.5);
 qa[1].push_back(i); qa[1].push_back(1.25); qb[0].push_back(i); qm[3].push_back(i); $display("%p %p %p", qa, qb, qm); y = qa[1].pop_back(); x = qb[0].pop_back(); $display("%f %f", y, x);
 w.push_back('{1, 2.5}); w[0].push_back(i); $display("%p", w); q = '{1, i, 2.5}; s = '{1, i, 2.5}; $display("%p %p %f %f %f", q, s, q.sum(), s.sum(), tot(q)); s = {s, i, 1.5}; q = {i, q, 1}; $display("%p %p %f", q, s, tos(s)); d = new[2]; sd = new[3]; sd[1] = i; d[0] = i; $display("%p %p", d, sd);
 q.sort(); s.rsort(); $display("%p %p", q, s); s.sort(); $display("%p", s); q = q.find with (item > 1); s = s.find(z) with (z < 3); $display("%p %p", q, s); end endmodule
module t_rw; real q[$], f[3], d[], m[string]; shortreal s[$], sm[int]; int n[$], i; real x; real r2[2][3]; typedef struct {string a; real q[$]; shortreal s[$];} st_rw; st_rw r; class c_rw; real q[$]; shortreal f[3]; endclass c_rw o;
 initial #20 begin o = new; q = '{3.5, -1, 0.25, -7}; f = '{2.5, -3, 1.5}; d = '{-2, -5, 1}; m["a"] = 1.5; m["b"] = 2.25; s = '{1.5, -2, 0.75}; sm[4] = 2.5; sm[1] = -1.5; n = '{1, 2, 3, 4};
 $display("%f %f %f %f %f %f", q.sum(), f.sum(), d.sum(), m.sum(), s.sum(), sm.sum()); $display("%f %f %f %f", q.product(), f.product(), m.product(), s.product());
 $display("%f %f", q.sum, s.sum); $display("%f", q.sum() with (item * 2)); $display("%f", n.sum() with (item * 0.5)); $display("%0d", q.sum() with (int'(item))); $display("%0d", int'(q.sum())); i = q.sum(); $display("%0d", i); x = n.sum(); $display("%f", x);
 q = q.min(); $display("%p", q); s = s.max(); $display("%p", s); q = d.max(); $display("%p", q); q = f.min(); $display("%p", q); q = f.min(z) with (-z); $display("%p", q); n = n.find with (item * 0.5 > 1.2); $display("%p", n); n.rsort with (item * -0.5); $display("%p", n);
 q = '{3.5, -1, 0.25, -7}; q.sort(); $display("%p", q); q.rsort(); $display("%p", q); f.sort(); $display("%p", f[0]); d.rsort(); $display("%p", d); q.sort with (item * item); $display("%p", q); q.push_back(-1); q = q.unique(); $display("%0d", q.size());
 r.q = '{4.5, -2}; r.s = '{0.5, 2}; $display("%f %f", r.q.sum(), r.s.sum()); r.q.sort(); $display("%p", r.q); x = r.q.pop_front() + r.s.pop_back(); $display("%f", x); i = r.q.pop_front(); $display("%0d", i);
 o.q = '{4.5, -2}; o.f = '{1, -2, 0.25}; $display("%f %f", o.q.sum(), o.f.sum()); o.q.sort(); $display("%p", o.q); o.f.rsort(); $display("%f", o.f[0]); x = o.q.pop_front(); $display("%f %f", x, o.q.pop_front()); if (o.q.sum() == 0) $display("empty"); q = '{1.5, 2.5}; if (q.pop_front() > 1.2) $display("yes"); $display("%s", q.pop_front() < 2 ? "low" : "high");
 r2 = '{'{1, 2, 3.5}, '{4, 5, 6}}; $display("%f", r2[0].sum()); q = {}; $display("%f %f", q.sum(), q.pop_front()); end endmodule
module t_rp; real d[], q[$], f[2], m[string]; typedef struct {real r; string s; real q[$]; real m[int];} st_rp; st_rp s; shortreal sr[$]; initial #40 begin
 q.push_back(1.5); d = '{2.5, 1}; f = '{0.1, 3}; m["a"] = 1e30; s.r = 4; s.s = "x"; s.q = '{7.25}; s.m[1] = 0.5; sr.push_back(0.1);
 $display("%p", q); $display("%p", d); $display("%p", f); $display("%p", m); $display("%p", s); $display("%p", s.q); $display("%p", s.m);  $display("%p", sr); end endmodule
module t_rq; class c_rq; int v; endclass typedef struct {real r; int i;} fl_rq; typedef struct {string s; int i;} rec_rq; typedef enum {A,B} en_rq;
 fl_rq f[int]; rec_rq r[string]; c_rq o[int]; en_rq e[int]; real rr[int][2]; real rq[2][$]; rec_rq dd[2][$]; fl_rq ff[int][$]; shortreal sr[$], sf[2], sm[int], sd[]; string ms[int][$]; initial #60 begin
 f[1] = '{1.5, 2}; r["k"] = '{"a", 3}; o[1] = new; o[2] = null; e[4] = B; rr[2][1] = 2.5; rq[1].push_back(0.5); dd[0].push_back('{"z", 4}); ff[3].push_back('{0.25, 1}); sr.push_back(0.5); sr.push_front(1.5); sr[0] = sr[0] * 2; sf[1] = 0.25; sm[3] = 0.75; sd = new[2]; sd[1] = 4.5; ms[1].push_back("q");
 $display("%p", f); $display("%p", r); $display("%p", o); $display("%p", e); $display("%p", rr); $display("%p", rq); $display("%p", dd); $display("%p", ff); $display("%p %f", sr, sr[1]); $display("%p", sf); $display("%p", sm); $display("%p", sd); $display("%p", ms); end endmodule
module t; t_rs rs(); t_rw rw(); t_rp rp(); t_rq rq(); initial #80 $finish; endmodule
