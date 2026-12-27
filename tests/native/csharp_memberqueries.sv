// $size, $left and the others for fields of objects, records and virtual interfaces, and for rows
module one; class c; int own[4]; int two[2][5:3]; static int s[7]; int q[$] = {1, 2}; logic [6:1] v; string t = "abc"; endclass c o; int k = 2;
 function automatic c get(); return o; endfunction
 initial begin o = new; $display("%0d %0d %0d %0d %0d", $size(o.own), $size(o.two), $size(o.two, 2), $size(o.s), $size(o.q)); $display("%0d %0d %0d %0d %0d", $left(o.two, 2), $right(o.two[0]), $high(o.own), $low(o.two, 2), $dimensions(o.two));
 $display("%0d %0d %0d %0d", $bits(o.own), $bits(o.v), $size(o.v), $left(o.v)); $display("%0d %0d %0d", $size(o.two, k), $increment(o.two, 2), $unpacked_dimensions(o.two)); $display("%0d %0d", $size(c::s), $high(c::s));
 $display("%0d %0d", $size(get().own), $bits(get().v)); end endmodule
interface ifc; logic [7:2] v; int a[3]; int q[$]; endinterface
module sub; int m[4][2]; logic [9:0] w; int q[$] = '{1, 2, 3}; endmodule
module two;
  typedef struct {int a[5]; logic [3:1] b; int q[$];} r; typedef struct packed {logic [6:3] x; logic [1:0][4:0] y;} p; 
  class c; r rec; p pk; int m[string]; int d[]; rand bit [5:0] z[2]; int rows[$][3]; int nest[2][$];
    function void show(); $display("%0d %0d %0d %0d", $size(this.z), $size(z), $size(this.d), $high(d)); $display("%0d %0d", $size(rec.a), $left(this.rec.b)); endfunction endclass
  c o; r s; p u; r list[2]; ifc i(); virtual ifc vi = i; sub x(); int k = 1;
  initial begin
    o = new; o.d = new[6]; o.m["a"] = 1; o.m["b"] = 2; o.rec.q = '{1, 2}; s.q = '{4}; o.rows.push_back('{1, 2, 3}); o.nest[1] = '{5, 6};
    #1 o.show();
    $display("%0d %0d %0d %0d", $size(s.a), $left(s.b), $size(s.q), $right(s.b)); $display("%0d %0d %0d", $left(u.x), $size(u.y), $size(u.y, 2));
    $display("%0d %0d %0d %0d", $left(o.pk.x), $size(o.pk.y), $size(o.rec.a), $size(o.rec.q)); $display("%0d %0d %0d", $size(o.m), $size(o.d), $high(o.d));
    $display("%0d %0d %0d %0d", $size(i.v), $right(i.v), $size(i.a), $size(vi.a)); $display("%0d %0d %0d", $left(vi.v), $size(vi.q), $size(i.q));
    $display("%0d %0d %0d %0d", $size(x.m), $size(x.m, 2), $left(x.w), $size(x.q)); $display("%0d %0d", $size(list[k].a), $size(list[k].q));
    $display("%0d %0d %0d", $size(o.rows), $size(o.rows[0]), $size(o.nest[k])); $display("%0d %0d %0d", $left(o.d), $low(o.d), $increment(o.d)); $display("%0d %0d", $unpacked_dimensions(o.d), $dimensions(o.d));
  end
endmodule
module three; int r[$][3]; int n[2][$]; int three[2][$][4]; int k = 1; string sa[3]; real ra[2][5]; typedef int tt[6][2]; tt ty; class c; tt ty; string sa[3]; int three[2][$][4]; endclass c o; string str = "abc";
 initial begin o = new; r.push_back('{1, 2, 3}); n[1] = '{4, 5}; three[1].push_back('{1, 2, 3, 4}); o.three[0].push_back('{1, 2, 3, 4}); $display("%0d %0d %0d %0d", $size(r[0]), $size(n[k]), $size(n), $left(r[0]));
 $display("%0d %0d %0d", $size(three), $size(three[k]), $size(three[1][0])); $display("%0d %0d %0d %0d", $size(sa), $size(ra), $size(ra[1]), $size(ra, 2)); $display("%0d %0d %0d", $size(ty), $size(ty[0]), $size(tt));
 $display("%0d %0d %0d", $size(o.ty), $size(o.ty[k]), $size(o.sa)); $display("%0d %0d %0d", $size(o.three), $size(o.three[0]), $size(o.three[0][0])); $display("%0d", $bits(o.ty)); end endmodule
module t; one a(); two b(); three c(); initial #5 $finish; endmodule
