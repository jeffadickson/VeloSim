// Patterns for elements of queues, dynamic arrays, maps and formals that are packed rows.
module t_zza;
  typedef logic [2:0][15:0] rows_zza; typedef struct packed {logic [2:0] f0;} rec_zza; typedef logic [1:3][0:0] ones_zza; typedef logic [1:3][4:0] five_zza;
  typedef rec_zza frec [0:3]; typedef rec_zza drec [3:0];
  function automatic rows_zza f1(input rows_zza a[]); return a[1]; endfunction
  function automatic rows_zza f2(input rows_zza a[$]); return a[1]; endfunction
  function automatic rows_zza f3(input rows_zza a[2]); return a[1]; endfunction
  int k = 5; ones_zza o[$]; five_zza v[$]; frec m[int]; drec md[int]; rows_zza r[$], mr[int];
  initial #0 begin
    $display("%h", f1('{'{1: k, 2: 7, 0: 9}, '{k + 1, 2, 3}}));
    $display("%h", f2('{'{k, 7, 9}, '{1: k + 1, 2: 2, 0: 3}}));
    $display("%h", f3('{'{k, 7, 9}, '{1: k + 1, 2: 2, 0: 3}}));
    r = '{'{k, 7, 9}, '{1: k + 1, 2: 2, 0: 3}}; $display("%h %h", r[0], r[1]);
    mr = '{3: '{k, 7, 9}, 4: '{1: k + 1, 2: 2, 0: 3}}; $display("%h %h", mr[3], mr[4]);
    o = '{'{k, k + 1, k}, '{1: k, 3: k + 1, 2: k}}; $display("%b %b", o[0], o[1]);
    v = '{'{k, k + 1, k}, '{1: k, 3: k + 1, 2: k}}; $display("%b %b", v[0], v[1]);
    o = '{{'1, k, 1'b0}, '{'{1'b1}, '{1'b0}, '{1'b1}}}; $display("%b %b", o[0], o[1]);

  end
endmodule
typedef struct packed {logic [2:0] f0; logic [32:0] f1;} rec_zzd; typedef rec_zzd [1:0] rr_zzd; 
interface bi_zzd; rr_zzd x; function automatic rr_zzd id(input rr_zzd a); return a; endfunction endinterface
module t_zzd;
  int k = 5; rr_zzd a; bi_zzd i(); virtual bi_zzd v = i; 
  initial #20 begin
    a = v.id('{2{'{f0: k, f1: k + 1}}}); $display("%h", a);
    a = v.id('{1: '{f0: k, f1: k + 1}, 0: '{f0: k, f1: k + 1}}); $display("%h", a);
    a = v.id('{'{f0: k, f1: k + 1}, '{f0: k, f1: k + 1}}); $display("%h", a);
  end
endmodule
typedef struct packed {logic [2:0] f0; logic [32:0] f1;} rec_zze; typedef logic [3:1][3:0] r3_zze; typedef r3_zze ff [1:3]; typedef rec_zze fr_zze[2]; typedef rec_zze fr2_zze[2][2]; typedef r3_zze dy_zze[]; typedef rec_zze qr_zze[$]; typedef r3_zze ff2_zze[2][2];
module t_zze;
  int k = 5; ff b; fr_zze c; fr2_zze d; dy_zze y; qr_zze q; ff2_zze e; logic s;
  task automatic t6(output r3_zze a[$]); a.push_back('{1: k, 2: 9'(3), 3: 1}); a.push_front('{1: 1, 2: 9'(3), 3: 1}); a.insert(1, '{1: 2, 2: 9'(3), 3: 1}); endtask
  task automatic t7(output rec_zze a[$]); a.push_back('{f1: k, f0: 1}); a.push_front('{default: 1}); endtask
  r3_zze z[$]; rec_zze w[$];
  initial #40 begin
    b = ff'{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; $display("%h %h %h", b[1], b[2], b[3]);
    b = ff'{2: '{3{7'(k)}}, 1: '{1: k, 2: 9'(3), 3: 1}, 3: '{2: k, 1: 3, 3: k + 1}}; $display("%h %h %h", b[1], b[2], b[3]);
    b = k > 3 ? ff'{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}} : b; $display("%h %h %h", b[1], b[2], b[3]);
    c = fr_zze'{'{f1: k, f0: 1}, '{2, k}}; $display("%h %h", c[0], c[1]);
    c = fr_zze'{1: '{f1: k, f0: 1}, 0: '{2, k}}; $display("%h %h", c[0], c[1]);
    d = fr2_zze'{'{'{f1: k, f0: 1}, '{2, k}}, '{2{'{f1: k, f0: 3}}}}; $display("%h %h %h %h", d[0][0], d[0][1], d[1][0], d[1][1]);
    e = ff2_zze'{'{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}}, '{2{'{2: k, 1: 3, 3: k + 1}}}}; $display("%h %h %h %h", e[0][0], e[0][1], e[1][0], e[1][1]);
    y = dy_zze'{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}}; $display("%h %h", y[0], y[1]);
    q = qr_zze'{'{f1: k, f0: 1}, '{2, k}}; $display("%h %h", q[0], q[1]);
    t6(z); $display("%h %h %h", z[0], z[1], z[2]);
    t7(w); $display("%h %h", w[0], w[1]);
  end
endmodule
module t_zzg;
  typedef struct packed {logic [2:0] f0; logic [32:0] f1;} rec_zzg; typedef logic [3:1][3:0] r3_zzg; typedef r3_zzg row_zzg[2]; typedef rec_zzg rrow_zzg[2]; typedef byte b3_zzg[2:0];
  int k = 5; r3_zzg d[], q[$], m[int]; rec_zzg rd[]; b3_zzg x[], xq[$], xm[int]; rrow_zzg rm[int]; row_zzg wq[$]; rrow_zzg yq[$];
  class c_zzg; r3_zzg d[], q[$], m[int]; b3_zzg xq[$]; b3_zzg xm[int]; endclass
  c_zzg o = new;
  task automatic t5(output r3_zzg a[]); a = new[2]; a[1] = '{1: k, 2: 9'(3), 3: 1}; a[0] = '{default: k}; endtask
  task automatic t6(output rec_zzg a[]); a = new[2]; a[1] = '{f1: k, f0: 1}; a[0] = '{k, 1}; endtask
  initial #60 begin
    d = new[2]; d[1] = '{1: k, 2: 9'(3), 3: 1}; d[0] = '{default: k}; $display("%h %h", d[0], d[1]);
    q = '{0, 0}; q[1] = '{1: k, 2: 9'(3), 3: 1}; q[0] = '{default: k}; $display("%h %h", q[0], q[1]);
    m[1] = '{1: k, 2: 9'(3), 3: 1}; m[0] = '{3{k}}; $display("%h %h", m[0], m[1]);
    o.d = new[2]; o.d[1] = '{1: k, 2: 9'(3), 3: 1}; o.d[0] = '{default: k}; $display("%h %h", o.d[0], o.d[1]);
    o.q = '{0, 0}; o.q[1] = '{1: k, 2: 9'(3), 3: 1}; o.q[0] = '{default: k}; $display("%h %h", o.q[0], o.q[1]);
    o.m[1] = '{1: k, 2: 9'(3), 3: 1}; o.m[0] = '{default: k}; $display("%h %h", o.m[0], o.m[1]);
    t5(d); $display("%h %h", d[0], d[1]);
    t6(rd); $display("%h %h", rd[0], rd[1]);
    x = '{'{2: 5, 1: k, 0: 1}, '{0: 5, default: 2}, '{default: 7}}; foreach (x[i,j]) $write(" %0d", x[i][j]); $display;
    xq = '{'{2: 5, 1: k, 0: 1}, '{0: 5, default: 2}, '{default: 7}}; foreach (xq[i,j]) $write(" %0d", xq[i][j]); $display;
    xq.push_back('{2: 5, 1: k, 0: 1}); $display("%p", xq[3]);
    xq[0] = '{0: 5, default: 2}; $display("%p", xq[0]);
    xm[4] = '{0: 5, default: 2}; $display("%p", xm[4]);
    rm[4] = '{1: '{f1: 5, f0: 2}, 0: '{2, 3}}; $display("%h %h", rm[4][0], rm[4][1]);
    rm[4] = '{1: '{f1: 5, f0: 2}, default: 1}; $display("%h %h", rm[4][0], rm[4][1]);
    wq = '{'{'{1: 2, default: k}, '{1, 2, 3}}, '{2{'{k, 1, 3}}}}; $display("%h %h %h %h", wq[0][0], wq[0][1], wq[1][0], wq[1][1]);
    yq = '{'{1: '{f1: 5, f0: 2}, 0: '{k, 3}}}; $display("%h %h", yq[0][0], yq[0][1]);
    o.xq = '{'{2: 5, 1: k, 0: 1}, '{0: 5, default: 2}}; $display("%p", o.xq);
    o.xm[4] = '{0: 5, default: 2}; $display("%p", o.xm[4]);
  end
endmodule
module t_zzk; typedef logic [79:0] w_t_zzk; typedef w_t_zzk r_t_zzk[2]; typedef w_t_zzk d_t_zzk[2][3]; typedef int i_t_zzk[2]; typedef logic [79:0] e_t_zzk[2];
 r_t_zzk m[string]; d_t_zzk d[int]; i_t_zzk im[int]; e_t_zzk em[int]; r_t_zzk a='{80'h1,80'h2}; i_t_zzk b='{3,4}; d_t_zzk c; int k=1;
class c0_zzk; r_t_zzk m[int]; i_t_zzk im[string]; static r_t_zzk s[int]; endclass
c0_zzk o=new;
initial #80 begin m["x"]=a; $display("%0h %0h", m["x"][0], m["x"][k]);
 d[4][0][0]=0; d[4][1][2]=5; $display("%0h %0h", d[4][1][2], d[4][k][k]);
 im[4]=b; $display("%0h %0h", im[4][0], im[4][k]);
 em[4]=a; $display("%0h %0h", em[4][0], em[4][k]);
 o.m[4]=a; $display("%0h %0h", o.m[4][0], o.m[4][k]);
 o.im["a"]=b; $display("%0h %0h", o.im["a"][0], o.im["a"][k]);
 c0_zzk::s[4]=a; $display("%0h %0h", c0_zzk::s[4][0], c0_zzk::s[4][k]);
 begin automatic r_t_zzk l[int]; l[4]=a; $display("%0h %0h", l[4][0], l[4][k]); end
end endmodule
module t; t_zza zza(); t_zzd zzd(); t_zze zze(); t_zzg zzg(); t_zzk zzk(); initial #100 $finish; endmodule
