// Stores of parts of vectors through a virtual interface keep the other bits, blocking and nonblocking.
interface bi_zzb; typedef logic x_t_zzb; endinterface
module t_zzb;
  typedef struct packed {logic [4:0] f0; logic [11:0] f1;} rec_zzb; typedef rec_zzb [1:0] rr_zzb; typedef rec_zzb ff [1:0]; typedef logic [1:3][3:1][4:0] r3_zzb;
  typedef logic [2:0][15:0] rows_zzb;
  int k = 5; r3_zzb x; rows_zzb y;
  function automatic rows_zzb f1(input rows_zzb a[]); return a[1]; endfunction
  function automatic rr_zzb g(input rr_zzb a); return a; endfunction
  function automatic ff h(input ff a); return a; endfunction
  function automatic r3_zzb q(input r3_zzb a); return a; endfunction
  rr_zzb a; ff b;
  initial #0 begin
    x = r3_zzb'{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; $display("%h", x);
    x = '{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; $display("%h", x);
    x = q('{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}); $display("%h", x);
    a = g('{2{'{f0: k, f1: k + 1}}}); $display("%h", a);
    b = h('{2{'{f0: k, f1: k + 1}}}); $display("%h %h", b[0], b[1]);
    a = '{2{'{f1: k, f0: k + 1}}}; $display("%h", a);
    b = '{2{'{f1: k, f0: k + 1}}}; $display("%h %h", b[0], b[1]);
    y = f1(.a('{'{1: k, 2: 7, 0: 9}, '{k + 1, 2, 3}})); $display("%h", y);
  end
endmodule
typedef struct packed {logic [2:0] f0; logic [32:0] f1;} rec_zzc; typedef rec_zzc [1:0] rr_zzc; typedef logic [3:1][3:0] r3_zzc; typedef r3_zzc ff [1:3];
interface bi_zzc; rr_zzc x; function automatic rr_zzc id(input rr_zzc a); return a; endfunction function automatic ff ig(input ff a); return a; endfunction endinterface
module t_zzc;
  int k = 5; rr_zzc a; ff b; bi_zzc i(); virtual bi_zzc v = i; r3_zzc o[]; r3_zzc q[$]; r3_zzc p[2];
  function automatic ff h(input ff a); return a; endfunction
  function automatic ff h2(input ff a = '{'{3{7'(3)}}, '{1: 4, 2: 9'(3), 3: 1}, '{2: 4, 1: 3, 3: 4 + 1}}); return a; endfunction
  function automatic ff h3; return '{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; endfunction
  task automatic t1(output r3_zzc a[]); a = '{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; endtask
  task automatic t2(output r3_zzc a[$]); a = '{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; endtask
  task automatic t3(output r3_zzc a[2]); a = '{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}}; endtask
  task automatic t4(output r3_zzc a[2]); a[1] = '{1: k, 2: 9'(3), 3: 1}; a[0] = '{default: k}; endtask
  task automatic t5(output r3_zzc a[]); a = new[2]; a[1] = '{1: k, 2: 9'(3), 3: 1}; a[0] = '{default: k}; endtask
  task automatic t6(output r3_zzc a[$]); a.push_back('{1: k, 2: 9'(3), 3: 1}); a = {a, a[0]}; endtask
  initial #20 begin
    a = v.id('{2{'{f0: k, f1: k + 1}}}); $display("%h", a);
    a = i.id('{2{'{f0: k, f1: k + 1}}}); $display("%h", a);
    b = ff'{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; $display("%h %h %h", b[1], b[2], b[3]);
    b = '{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}; $display("%h %h %h", b[1], b[2], b[3]);
    b = h('{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}); $display("%h %h %h", b[1], b[2], b[3]);
    b = v.ig('{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}); $display("%h %h %h", b[1], b[2], b[3]);
    b = i.ig('{'{3{7'(k)}}, '{1: k, 2: 9'(3), 3: 1}, '{2: k, 1: 3, 3: k + 1}}); $display("%h %h %h", b[1], b[2], b[3]);
    b = h2(); $display("%h %h %h", b[1], b[2], b[3]);
    b = h3(); $display("%h %h %h", b[1], b[2], b[3]);
    t1(o); $display("%h %h %h", o[0], o[1], o[2]);
    t2(q); $display("%h %h %h", q[0], q[1], q[2]);
    t3(p); $display("%h %h", p[0], p[1]);
    t4(p); $display("%h %h", p[0], p[1]);
    t5(o); $display("%h %h", o[0], o[1]);
    t6(q); $display("%h %h", q[0], q[1]);
  end
endmodule
interface bi_zzvn; logic [7:0] d; logic [99:0] w; struct packed {logic [3:0] f; logic [11:0] g;} s; logic q; logic [7:0] m[3]; endinterface
class drv_zzvn; virtual bi_zzvn v; task run(); v.d[3] <= 1; v.w[70] <= 1; v.s.f <= 4'ha; v.q <= 1; v.m[1][3] <= 1; endtask endclass
module t_zzvn; int k = 2; logic [31:0] a, b; bi_zzvn i(); virtual bi_zzvn v = i; drv_zzvn r = new; logic clk = 0; int n = 0;
always #5 clk = ~clk;
always @(posedge clk) begin n <= n + 1; v.d[n % 8] <= n[0]; v.w[(n * 13) % 100 +: 7] <= n; v.s.g[n % 12] <= 1; if (n == 7) v.s <= 16'h1234; v.d[1] = n[1]; {v.d[7:6], v.w[3:0], a} <= {n[1:0], n[3:0], n}; end
always @(negedge clk) begin $display("%0d %h %h %h %h", n, i.d, i.w, i.s, a); if (n > 20); end
initial #40 begin r.v = i; v.d = 0; v.w = 0; v.s = 0; v.d[3] = 1; v.d[k+:2] = 3; v.w[70] = 1; v.w[k*8+:8] = 8'haa; v.d[7:6] <= 2; v.s.g = 5; v.s.f <= 3; v.s.g[4] = 1; #1 $display("%h %h %h", i.d, i.w, i.s);
 v.d = 1; v.d <= 5; v.d = 2; #1 $display("%h", i.d); v.d[0] <= 0; v.d[0] = 1; v.d[7] = 1; v.w <= 9; v.w[99] <= 1; v.w = 77; #1 $display("%h %h", i.d, i.w);
 v.m[0] = 0; v.m[1] = 0; v.m[2] = 0; r.run(); #1 $display("%h %h %h %b", i.d, i.w, i.s, i.q); v.w[k*40 +: 50] = '1; v.w[5 -: 10] = 0; v.w[10:3] += 3; v.d[k]++; v.d[k+1] ^= 1; #1 $display("%h %h", i.d, i.w);
 {v.d[3:0], a, v.w[7:0]} = 44'h123456789ab; #0 $display("%h %h %h", v.d, v.w, a); end endmodule
interface bi_zzvv; logic [7:0] d; logic [99:0] w; logic [7:0] m[3]; endinterface
module t_zzvv; int k = 2; bi_zzvv i(); virtual bi_zzvv v = i;
initial #60 begin v.d = 0; v.w = 0; v.d[3] = 1; v.d[k+:2] = 3; v.w[70] = 1; v.w[k*8+:8] = 8'haa; v.d[7:6] <= 2; #1 $display("%h %h", i.d, i.w); v.m[k][3] = 1; end endmodule
module t_zznb; logic [7:0] d; 
initial #80 begin d = 0; d[3] = 1; d[7:6] <= 2; #1 $display("%h", d); d[0] = 1; d[5:4] <= 3; #1 $display("%h", d); end endmodule
module t; t_zzb zzb(); t_zzc zzc(); t_zzvn zzvn(); t_zzvv zzvv(); t_zznb zznb(); initial #100 $finish; endmodule
