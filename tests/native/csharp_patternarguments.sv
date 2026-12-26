// Patterns for arguments, results and defaults that are arrays, queues and dynamic arrays of records.
module t_fa; typedef struct packed {logic [3:0] a; logic [11:0] b; logic [7:0] c;} s_t_fa; typedef struct packed {logic [3:0] a; logic [11:0] b;} p_t_fa; s_t_fa x[3], y[4]; s_t_fa q[$]; s_t_fa d[]; p_t_fa w[2]; int k = 7;
 task automatic f3(output s_t_fa z[3]); z = '{'{1, 2, 3}, '{a:'1, b:4, c:5}, 24'(k)}; endtask
 task automatic f4(output s_t_fa z[4]); z = '{'{1, 2, 3}, 24'h5, '{a:'1, b:4, c:5}, {8'h1, 8'(k)}}; endtask
 task automatic fq(output s_t_fa z[$]); z = '{'{1, 2, 3}, 24'h5, '{a:'1, b:4, c:5}}; z.push_back('{1, 1, 1}); endtask
 task automatic fd(output s_t_fa z[]); z = '{'{1, 2, 3}, 24'(k), '{a:'1, b:4, c:5}}; endtask
 task automatic g3(output s_t_fa z[3], inout s_t_fa e[3]); z = '{24'(k), 24'h2, 24'h3}; e = '{default: 24'(k)}; e[1] = '{1, 2'(k), 1'(k)}; z[2] = '{c:1'(k), default: 1'b1}; endtask
 task automatic g2(output p_t_fa z[2]); z = '{16'(k), 1'(k)}; endtask
 function automatic p_t_fa h(input p_t_fa z[2]); return z[0] ^ z[1]; endfunction
 initial #0 begin f3(x); $display("%h %h %h", x[0], x[1], x[2]); f4(y); $display("%h %h %h %h", y[0], y[1], y[2], y[3]); fq(q); $display("%h %h %h %h", q[0], q[1], q[2], q[3]); fd(d); $display("%h %h %h", d[0], d[1], d[2]);
 g3(x, x); $display("%h %h %h", x[0], x[1], x[2]); g2(w); $display("%h %h %h", w[0], w[1], h('{'{1, 3'(k)}, 2'(k)})); end endmodule
module t_fb2; typedef struct packed {logic [3:0] a; logic [11:0] b;} p_t_fb2; int k = 7; p_t_fb2 r; typedef p_t_fb2 pa_t_fb2[2]; class c_fb2; function p_t_fb2 m(input p_t_fb2 z[2]); return z[0]; endfunction function p_t_fb2 mq(input p_t_fb2 z[$]); return z[0]; endfunction endclass c_fb2 o = new;
 function automatic p_t_fb2 h(input p_t_fb2 z[2]); return z[0]; endfunction function automatic p_t_fb2 ha(input pa_t_fb2 z); return z[0]; endfunction
 function automatic p_t_fb2 hq(input p_t_fb2 z[$]); return z[0]; endfunction function automatic p_t_fb2 hd(input p_t_fb2 z[]); return z[0]; endfunction
 task automatic tk(input p_t_fb2 z[2]); $display("tk %h", z[0]); endtask
 p_t_fb2 lq[$], la[2], ld[]; p_t_fb2 lm[int];
 initial #20 begin automatic p_t_fb2 aq[$] = '{'{1, 3'd2}}; r = h('{'{1, 3'd2}, 2'd1}); $display("h %h", r); r = h('{'{1, 3'd2}, '{1, 3'd2}}); $display("h2 %h", r); r = ha('{'{1, 3'd2}, 2'd1}); $display("ha %h", r);
  r = hq('{'{1, 3'd2}, 2'd1}); $display("hq %h", r); r = hd('{'{1, 3'd2}, 2'd1}); $display("hd %h", r); r = o.m('{'{1, 3'd2}, 2'd1}); $display("m %h", r); r = o.mq('{'{1, 3'd2}, 2'd1}); $display("mq %h", r); tk('{'{1, 3'd2}, 2'd1});
  lq = '{'{1, 3'd2}, 2'd1}; la = '{'{1, 3'd2}, 2'd1}; ld = '{'{1, 3'd2}, 2'd1}; lm[3] = '{1, 3'd2}; $display("l %h %h %h %h %h", lq[0], la[0], ld[0], lm[3], aq[0]);
  lq = {'{1, 3'd2}, lq}; lq.push_back('{1, 3'd2}); lq[1] = '{1, 3'd2}; $display("lq %h %h %h", lq[0], lq[1], lq[$]); lq <= '{'{1, 3'd3}, 2'd1}; #1 $display("nb %h", lq[0]); end endmodule
typedef struct packed {logic [3:0] a; logic [11:0] b;} p_t_fc; typedef p_t_fc pa_t_fc[2]; typedef struct {int a; byte b;} u_t_fc; typedef p_t_fc pp_t_fc[2][2];
module s_fc(input p_t_fc i[2], input pa_t_fc j, output p_t_fc o); assign o = i[0] ^ j[1]; endmodule
module t_fc; int k = 3; class c_fc; pa_t_fc f = '{'{1, 3'd2}, 2'd1}; p_t_fc g[2]; function pa_t_fc r(); return '{'{1, 3'd2}, '{b:1, a:2}}; endfunction task st(); g = '{1:'{1, 3'd2}, 0:'{b:1, a:2}}; endtask function int d(input p_t_fc z[2] = '{'{1, 3'd2}, 2'd1}, input u_t_fc w[2] = '{'{1, 2}, '{b:3, a:4}}); return z[0] + w[1].b; endfunction endclass c_fc o = new;
 function automatic pa_t_fc r(int m); pa_t_fc x; if (m == 0) return '{'{1, 3'd2}, 2'd1}; if (m == 1) return '{default: '{1, 3'd2}}; x = '{0:'{1, 3'd2}, default:'{b:1, a:2}}; return x; endfunction
 function automatic int d(input p_t_fc z[2] = '{'{1, 3'd2}, 2'd1}, input u_t_fc w[2] = '{'{1, 2}, '{b:3, a:4}}, input p_t_fc q[$] = '{'{1, 3'd2}}); return z[0] + w[1].b + q[0]; endfunction
 function automatic p_t_fc h(input p_t_fc z[2]); return z[0] ^ z[1]; endfunction function automatic int hu(input u_t_fc z[2]); return z[0].a * 100 + z[1].b; endfunction function automatic p_t_fc h2(input pp_t_fc z); return z[0][1] ^ z[1][0]; endfunction
 pa_t_fc x; pp_t_fc y; p_t_fc o1; p_t_fc m[int], ms[string]; p_t_fc pv = 16'h4005; s_fc s1('{'{1, 3'd2}, 2'd1}, '{'{1, 3'd2}, '{b:1, a:2}}, o1); pa_t_fc w[2]; struct {pa_t_fc v; int n;} ss; struct packed {p_t_fc [1:0] v; logic [3:0] n;} sp;
 initial #40 begin #1; x = r(0); $display("r0 %h %h", x[0], x[1]); x = r(1); $display("r1 %h %h", x[0], x[1]); x = r(2); $display("r2 %h %h", x[0], x[1]); $display("d %0d %0d", d(), o.d()); $display("port %h", o1);
 $display("h %h %h %h", h('{1:'{1, 3'd2}, 0:'{b:1, a:2}}), h('{default:'{1, 3'd2}}), h('{default:'1})); $display("h %h %h", h(k == 3 ? '{'{1, 3'd2}, 2'd1} : '{'{1, 1}, '{2, 2}}), h('{2{'{b:1, a:2}}})); $display("hu %0d", hu('{'{1, 2}, '{b:3, a:4}})); $display("h2 %h", h2('{'{'{1, 3'd2}, 2'd1}, '{2'd1, '{1, 3'd3}}}));
 x = o.r(); $display("cr %h %h", x[0], x[1]); o.st(); $display("cf %h %h %h %h", o.f[0], o.f[1], o.g[0], o.g[1]); y = '{'{'{1, 3'd2}, 2'd1}, '{2'd1, '{1, 3'd3}}}; $display("y %h %h %h %h", y[0][0], y[0][1], y[1][0], y[1][1]);
 y[1] = '{'{1, 3'd2}, '{b:1, a:2}}; $display("y1 %h %h", y[1][0], y[1][1]); w = '{'{'{1, 3'd2}, 2'd1}, '{2'd1, '{1, 3'd3}}}; $display("w %h %h", w[0][0], w[1][1]); ss = '{'{'{1, 3'd2}, 2'd1}, 5}; $display("ss %h %h %0d", ss.v[0], ss.v[1], ss.n); ss.v = '{'{1, 3'd3}, '{b:1, a:2}}; $display("sv %h %h", ss.v[0], ss.v[1]); sp = '{'{'{1, 3'd2}, 2'd1}, 5}; $display("sp %h", sp);
  $display("dv %h %h", h('{0:pv, default:pv}), h('{1:0, default:pv})); m[3] = '{1, 3'd2}; $display("m %h", m[3]); end endmodule
typedef struct packed {logic [3:0] a; logic [11:0] b;} p_t_fd; typedef p_t_fd pp_t_fd[2][2]; typedef int ii_t_fd[2][2];
module t_fd; int k = 3; function automatic p_t_fd h(input p_t_fd z[2]); return z[0] ^ z[1]; endfunction function automatic p_t_fd h2(input pp_t_fd z); return z[0][1] ^ z[1][0]; endfunction function automatic int hi(input int z[2]); return z[0] * 10 + z[1]; endfunction function automatic int h2i(input ii_t_fd z); return z[0][1] * 10 + z[1][0]; endfunction
 initial #60 begin
 $display("h %h", h(k == 3 ? '{16'd1, 16'd3} : '{16'd1, 16'd6}));
 $display("h %h", hi(k == 3 ? '{16'd1, 16'd3} : '{16'd1, 16'd6}));
 $display("h %h", h2('{'{16'd1, 16'd3}, '{16'd1, 16'd6}}));
 $display("h %h", h2i('{'{16'd1, 16'd3}, '{16'd1, 16'd6}}));
 end endmodule
module t; t_fa fa(); t_fb2 fb2(); t_fc fc(); t_fd fd(); initial #80 $finish; endmodule
