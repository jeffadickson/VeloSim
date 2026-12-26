// Patterns, queues, maps and arrays as arguments of functions and tasks of interfaces.
package done; int count; endpackage

// Records
typedef struct packed { logic [7:0] a; logic [3:0] b; } r_t;
typedef struct { int x; string s; } u_t;
interface ifc_patterns(input bit clk);
  r_t last; int cnt; int arr[3];
  task automatic put(input r_t r); last = r; cnt++; endtask
  function automatic int sum(input int v[3]); return v[0]+v[1]+v[2]; endfunction
  function automatic int ux(input u_t u); return u.x + u.s.len(); endfunction
  function void set(input r_t r); last = r; endfunction
endinterface
module m_patterns(ifc_patterns i); initial begin #2; i.put('{a:8'h11,b:4'h2}); if (i.last !== 12'h112) $display("%%Error m %h", i.last); end endmodule
module t_patterns; bit clk; ifc_patterns i(clk); m_patterns mm(i); virtual ifc_patterns v;
  initial begin
    i.put('{a:8'h12,b:4'h3}); if (i.last !== 12'h123) $display("%%Error 1 %h", i.last);
    i.put('{8'h45,4'h6}); if (i.last !== 12'h456) $display("%%Error 2 %h", i.last);
    i.set('{default:'1}); if (i.last !== 12'hfff) $display("%%Error 3 %h", i.last);
    if (i.sum('{1,2,3}) != 6) $display("%%Error 4");
    if (i.ux('{x:3,s:"abcd"}) != 7) $display("%%Error 5");
    v = i; v.put('{a:8'h78,b:4'h9}); if (i.last !== 12'h789) $display("%%Error 6 %h", i.last);
    if (v.sum('{4,5,6}) != 15) $display("%%Error 7");
    if (v.ux('{x:3,s:"ab"}) != 5) $display("%%Error 8");
    #5 done::count++;
  end
endmodule

// Arrays, also through a virtual interface
interface ifc_arrays; int a[3]; int got; 
  function automatic int sum(input int v[3]); return v[0]+v[1]+v[2]; endfunction
  function automatic void fill(output int v[3], input int b); foreach(v[i]) v[i]=b+i; endfunction
  function automatic void inc(ref int v[3]); foreach(v[i]) v[i]++; endfunction
  function automatic int qs(input int q[$]); return q.size() ? q[q.size()-1] : -1; endfunction
  function automatic int ds(input int q[]); int s; foreach(q[i]) s+=q[i]; return s; endfunction
  function automatic int as(input int m[string]); return m.num(); endfunction
  function automatic string ss(input string s[2]); return {s[0],s[1]}; endfunction
  task automatic slow(input int v[3], output int o[3]); #1; o=v; o[0]++; endtask
endinterface
class D_arrays; virtual ifc_arrays v; int m[3]; int q[$]; function new(virtual ifc_arrays x); v=x; endfunction
  task run(); int l[3]; int mp[string]; v.fill(l,5); if (l[2]!=7) $display("%%Error 1"); v.inc(l); if (v.sum(l)!=21) $display("%%Error 2 %0d", v.sum(l));
   v.fill(m,1); v.inc(m); if (m[0]!=2||m[2]!=4) $display("%%Error 3"); if (v.qs(q)!=-1) $display("%%Error 4"); q.push_back(4); if (v.qs(q)!=4) $display("%%Error 5"); 
   if (v.qs('{1,2,3})!=3) $display("%%Error 6"); if (v.ds('{1,2,3})!=6) $display("%%Error 7"); mp["a"]=1; if (v.as(mp)!=1) $display("%%Error 8"); if (v.ss('{"ab","c"})!="abc") $display("%%Error 9");
   v.slow('{7,8,9},l); if (l[0]!=8||l[2]!=9) $display("%%Error 10"); v.fill(v.a,9); if (v.a[1]!=10) $display("%%Error 11"); endtask endclass
module t_arrays; ifc_arrays i(); int sh; int g[3]; always_comb sh=i.a[1]+g[2]; virtual ifc_arrays vv; initial begin D_arrays d=new(i); d.run(); #1 if (sh!=10) $display("%%Error 12 %0d",sh); vv=i; vv.fill(g,20); #1 if (sh!=32) $display("%%Error 13 %0d",sh); done::count++; end endmodule

module t;
  t_patterns t_patterns_i();
  t_arrays t_arrays_i();
  initial #1000 begin
    if (done::count == 2) $display("IFACEARGUMENTS_OK");
    else $display("%0d of 2 finished", done::count);
    $finish;
  end
endmodule
