// Constant functions with arrays of records, and other things that are worked out before the simulation.
package done; int count; endpackage

// Members, whole records and patterns in local arrays
module t_functions;
  typedef struct packed { logic [7:0] a; logic [3:0] b; } r_t;
  typedef struct { int x; int y; } u_t;
  function automatic int f(int n); r_t l[4]; int s=0; for (int i=0;i<4;i++) begin l[i].a=i*n; l[i].b=i; end foreach(l[i]) s+=l[i].a+l[i].b; return s; endfunction
  function automatic int g(int n); u_t l[3]; int s=0; for (int i=0;i<3;i++) begin l[i].x=i*n; l[i].y=1; end foreach(l[i]) s+=l[i].x+l[i].y; return s; endfunction
  function automatic int h(); r_t l[2]; l = '{'{a:3,b:4},'{a:5,b:6}}; l[0]=l[1]; return l[0].a*16+l[0].b; endfunction
  localparam F=f(5), G=g(7), H=h();
  logic [F-1:0] z;
  initial begin if (F!=36||f(5)!=36||$bits(z)!=36) $display("%%Error f %0d", F); if (G!=24||g(7)!=24) $display("%%Error g %0d", G); if (H!=86||h()!=86) $display("%%Error h %0d", H); done::count++; end
endmodule

// A packed union in an array with negative bounds
module t_bounds;
  typedef union tagged { int A; logic [7:0] B; } u_t;
  u_t src[-1:0], dst[-1:0];
  int a[-1:0][1:0];
  initial begin a='{'{1,2},'{3,4}}; if (a[-1][1]!=1) $display("%%Error"); done::count++; end
endmodule

// q[$] on arguments
module t_lasts; 
  function automatic int a1(input int q[$]); return q[$]; endfunction
  function automatic int a2(input int q[$]); int s; s = q.size() ? q[$] : -1; return s; endfunction
  function automatic int a3(ref int q[$]); return q[$]; endfunction
  function automatic int a4(input int q[$]); return q.size()>0 ? q[$] : -1; endfunction
  int g[$] = '{1,2};
  initial begin if (a1(g) != 2 || a2(g) != 2 || a3(g) != 2 || a4(g) != 2) $display("%%Error 1"); done::count++; end endmodule
module t2_lasts; typedef int qt[$]; typedef struct {int a; int b;} r_t; class C; function string m(input string q[$], ref qt r); r[$]=5; r[$-1]+=1; return {q[$],q[$-1]}; endfunction endclass
 function automatic int s(input int q[$]); int x[$]; x=q[1:$]; q=q[0:$-1]; return x.size()*10+q.size(); endfunction
 function automatic int rr(input r_t q[$]); return q[$].b; endfunction
 initial begin C c=new; qt r='{1,2,3}; r_t k[$]; k.push_back('{1,2}); k.push_back('{3,4}); if (c.m('{"a","b"},r) != "ba" || r != '{1,3,5} || s(r) != 22 || rr(k) != 4) $display("%%Error 2"); done::count++; end endmodule

module t;
  t_functions t_functions_i();
  t_bounds t_bounds_i();
  t_lasts t_lasts_i();
  t2_lasts t2_lasts_i();
  initial #1000 begin
    if (done::count == 4) $display("CONSTANTRECORDS_OK");
    else $display("%0d of 4 finished", done::count);
    $finish;
  end
endmodule
