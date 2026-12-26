// Maps and rows declared with a named array type.
module t_zzm; typedef logic [79:0] w_t_zzm; typedef logic [39:0] n_t_zzm; typedef w_t_zzm r_t_zzm[2]; typedef n_t_zzm s_t_zzm[2]; r_t_zzm m[string]; r_t_zzm mi[int]; s_t_zzm ms[string]; r_t_zzm q[$]; r_t_zzm am='{80'h1,80'h2}; s_t_zzm b='{40'h1,40'h2};
class cm_zzm; r_t_zzm m[int]; r_t_zzm q[$]; r_t_zzm f; endclass
cm_zzm o=new; int k=1;
initial #0 begin m["x"]=am; $display("%0h", m["x"][0]); $display("%0h", m["x"][1]);
 mi[4]=am; $display("%0h %0h", mi[4][0], mi[4][k]);
 ms["x"]=b; $display("%0h %0h", ms["x"][0], ms["x"][k]);
 q.push_back(am); $display("%0h %0h", q[0][0], q[0][k]);
 o.m[3]=am; $display("%0h %0h", o.m[3][0], o.m[3][k]);
 o.q.push_back(am); $display("%0h %0h", o.q[0][0], o.q[0][k]);
 o.f=am; $display("%0h %0h", o.f[0], o.f[k]);
 m["x"][k]=80'h77777777777777777777; $display("%h %h", m["x"][0], m["x"][1]);
 mi[4][0]=80'h77777777777777777777; $display("%h %h", mi[4][0], mi[4][1]);
 mi[9][1]=80'h5; $display("%0d", mi.size());
 o.m[3][k]=80'h77777777777777777777; $display("%h %h", o.m[3][0], o.m[3][1]);
 q[0][k]=80'h77777777777777777777; $display("%h %h", q[0][0], q[0][1]);
 am = m["x"]; $display("%h %h", am[0], am[1]);
 $display("%h %h", m["x"][1][70:60], mi[4][k][5]);
end endmodule
module t_zzn; typedef logic [79:0] w_t_zzn; typedef w_t_zzn r_t_zzn[2]; 
 w_t_zzn m[string][2]; w_t_zzn mi[int][2]; r_t_zzn a='{80'h1,80'h2}; int k=1;
class cn_zzn; w_t_zzn m[int][2]; endclass
cn_zzn o=new;
initial #20 begin m["x"]=a; $display("%0h %0h", m["x"][0], m["x"][k]);
 mi[4]=a; $display("%0h %0h", mi[4][0], mi[4][k]);
 o.m[3]=a; $display("%0h %0h", o.m[3][0], o.m[3][k]);
 m["x"][k]=80'h77777777777777777777; $display("%h %h", m["x"][0], m["x"][1]);
 mi[9][1]=80'h5; $display("%0d", mi.size());
 a = m["x"]; $display("%h %h", a[0], a[1]);
end endmodule
module t; t_zzm zzm(); t_zzn zzn(); initial #40 $finish; endmodule
