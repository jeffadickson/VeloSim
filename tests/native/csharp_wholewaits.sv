// Waits on whole arrays, also through a virtual interface, and on events of other scopes.
package done; int count; endpackage

// Through a virtual interface
interface ifc_virtual; int a[4]; logic [7:0] m[2]; int n; event ev; endinterface
class D_virtual; virtual ifc_virtual v; int seen; function new(virtual ifc_virtual x); v=x; endfunction
  task run(); wait (v.a[2]==5); seen=1; @(v.a[1]); seen=2; wait(v.m[1]==8'h33 && v.a[0]>2); seen=3; @(v.a); seen=4; endtask endclass
module t_virtual; ifc_virtual i(); D_virtual d; int k=2;
 initial begin d=new(i); fork d.run(); join_none
  #1 i.a[1]=3; #1 if (d.seen!=0) $display("%%Error 0"); i.a[k]=5; #1 if (d.seen!=1) $display("%%Error 1 %0d", d.seen);
  i.a[3]=9; #1 if (d.seen!=1) $display("%%Error 1b"); i.a[1]=4; #1 if (d.seen!=2) $display("%%Error 2");
  i.m[1]=8'h33; #1 if (d.seen!=2) $display("%%Error 2b"); i.a[0]=3; #1 if (d.seen!=3) $display("%%Error 3");
  i.a[3]=10; #1 if (d.seen!=4) $display("%%Error 4 %0d", d.seen);
  done::count++; end
endmodule

// Several forms of always, and an array of a task
module sub_many; logic [70:0] w[3:1]; string s[2]; real r[2]; endmodule
module t_many;
  int a[4], n, m, h, q, k; bit [3:0] b[2][2]; bit clk; sub_many u();
  always @(a) n++;
  always @(a or b) m++;
  always @(u.w) h++;
  always @(posedge clk or b) q++;
  initial begin @(u.s) k = 1; @(u.r) k = 2; @(b, a) k = 3; end
  task automatic local_array; int l[2]; bit woke; fork begin @(l); woke = 1; end #1 l[1] = 1; join if (!woke) $display("%%Error local"); endtask
  task check(input int n1, m1, h1, q1, k1);
    #1 if (n != n1 || m != m1 || h != h1 || q != q1 || k != k1) $display("%%Error at %0t: %0d %0d %0d %0d %0d", $time, n, m, h, q, k);
  endtask
  initial begin
    #1 n = 0; m = 0; h = 0; q = 0;
    a[3] = 2; check(1, 1, 0, 0, 0);
    a[0] = 1; a[1] = 2; check(2, 2, 0, 0, 0);
    b[1][0] = 3; check(2, 3, 0, 1, 0);
    b[1][0] = 3; a[3] = 2; check(2, 3, 0, 1, 0);
    u.w[3] = 71'h1 << 70; check(2, 3, 1, 1, 0);
    u.w[2] = 1; clk = 1; check(2, 3, 2, 2, 0);
    u.s[1] = "x"; check(2, 3, 2, 2, 1);
    u.r[1] = 2.5; check(2, 3, 2, 2, 2);
    a[2] = 9; check(3, 4, 2, 2, 3);
    local_array();
    done::count++;
  end
endmodule

// always @(event of an instance or of a generate block)
module source_scopes(input bit c); event ev; always @(posedge c) ->ev; endmodule
module t_scopes; bit clk; always #5 clk=~clk; int k,l; if (1) begin : g event e2; always @(posedge clk) ->e2; end source_scopes u(clk);
 always @(u.ev) k++; always @(g.e2) l++;
 initial begin #52 if (k != 5 || l != 5) $display("%%Error %0d %0d",k,l); done::count++; end
endmodule

module t;
  t_virtual t_virtual_i();
  t_many t_many_i();
  t_scopes t_scopes_i();
  initial #1000 begin
    if (done::count == 3) $display("WHOLEWAITS_OK");
    else $display("%0d of 3 finished", done::count);
    $finish;
  end
endmodule
