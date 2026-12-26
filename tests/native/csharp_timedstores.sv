// Assignments whose value is taken now and stored later (IEEE 1800-2023 9.4.5), for more than plain variables.
package done; int count; endpackage

// Wide elements and whole arrays
module t_whole;
  logic [99:0] w[4]; int a[4], b[4]; logic [199:0] v; logic [7:0] m[2][3], m2[2][3];
  initial begin
    w[1] <= #3 100'h123456789abcdef0123456789;
    foreach (b[i]) b[i]=i+1;
    #0 a <= #5 b;
    m2 = '{'{1,2,3},'{4,5,6}}; m <= #4 m2;
    b[0]=99; m2[0][0]=77;
    w[2] <= #7 w[1];
    #4 if (w[1] !== 100'h123456789abcdef0123456789) $display("%%Error w1 %h", w[1]);
    if (a[0] != 0) $display("%%Error a early");
    #2 if (a[0]!=1||a[3]!=4) $display("%%Error a %p", a);
    if (m[0][0]!==1||m[1][2]!==6) $display("%%Error m %p", m);
    #3 if (w[2] !== 'x && w[2] !== 0) $display("%%Error w2 %h", w[2]);
    w <= #1 '{4{100'h5}}; #2 if (w[3] !== 5) $display("%%Error w3 %h", w[3]);
    done::count++;
  end
endmodule

// Arrays in combinational logic, records, class objects, interfaces and $time
interface ifc_mixed; logic [7:0] m[2]; logic [99:0] w; endinterface
class K_mixed; int a[2]; static int sa[2]; task go(int d, ref event e); a = #d '{d,d+1}; sa <= @e '{3,4}; endtask endclass
module t_mixed; bit clk; always #5 clk=!clk; event e; ifc_mixed i(); virtual ifc_mixed v;
 int a[7:4]; int b[2:5]; logic [99:0] w[1:3]; int d=3; int n; int sum; K_mixed k; logic [3:0][7:0] p[2];
 always_comb begin sum=0; foreach(a[j]) sum+=a[j]; end
 always_ff @(posedge clk) begin n<=n+1; b <= #2 '{n,n+1,n+2,n+3}; end
 always @(posedge clk) p <= #1 '{32'h1+n, 32'h100+n};
 initial begin k=new; v=i;
  a <= #d '{1,2,3,4}; d=9; #2 if (sum!=0) $display("%%Error 1"); #2 if (sum!=10||a[7]!=1||a[4]!=4) $display("%%Error 2 %p",a);
  a = @(posedge clk) '{5,6,7,8}; if ($time!=5||a[7]!=5) $display("%%Error 3 %0t",$time);
  #21 a <= #0 '{9,9,9,9}; #1;
  a <= @e '{0,0,0,1}; #1 if (sum!=36) $display("%%Error 6 %0d",sum); ->e; #1 if (sum!=1) $display("%%Error 7");
  w[2] <= #3 100'hf_00000000_00000000_00000000; w[3][70:60] <= #3 11'h7ff; #4 if (w[2][99:96]!=15||w[3][70:60]!=11'h7ff||w[3][59]!==1'b0 && w[3][59]!==1'bx) $display("%%Error 8 %h",w[3]);
  k.go(2,e); if (k.a[1]!=3) $display("%%Error 9"); #1 ->e; #1 if (K_mixed::sa[1]!=4) $display("%%Error 10 %p", K_mixed::sa);
  i.m <= #1 '{8'h1,8'h2}; v.w <= #2 100'h5; #3 if (i.m[1]!=2||i.w!=5) $display("%%Error 11");
  @(posedge clk); #1; if (b[2]!=n-2) $display("%%Error 12 %p %0d",b,n); #2 if (b[2]!=n-1||b[5]!=n+2) $display("%%Error 13 %p %0d",b,n); if (p[1]!=32'h100+n-1) $display("%%Error 14");
  done::count++; end
endmodule

// Members of the object that runs the task
module t_field; event e; class K; int a; static int sa; task go(int d, ref event e); a = #d d+1; sa <= @e 7; endtask endclass
 initial begin K k=new; k.go(2,e); if (k.a!=3||$time!=2) $display("%%Error 1"); #1 ->e; #1 if (K::sa!=7) $display("%%Error 2"); done::count++; end endmodule
module t2_field; class K; int a;  task go(int d); a = #d d+1;  endtask endclass
 initial begin K k=new; k.go(2); if (k.a!=3||$time!=2) $display("%%Error 1");  done::count++; end endmodule

// Array members of that object
module t_arrays; class K; int a[2];  task go(int d); a = #d '{d,d+1}; endtask endclass
 initial begin K k=new; k.go(2); if (k.a[0]!=2||$time!=2) $display("%%Error 1");  done::count++; end endmodule
module t2_arrays; event e; class K; static int sa[2]; int a[2];  task go(int d); sa <= #d '{d,d+1}; a<=#1 '{5,6}; endtask endclass
 initial begin K k=new; k.go(2); #1; #1 if (k.a[0]!=5) $display("%%Error 0"); #1 if (K::sa[0]!=2) $display("%%Error 1");  done::count++; end endmodule

// repeat (n) @(event) counts the events. The number is taken when the statement runs
module t_repeats; bit clk; always #5 clk=!clk; int a[2]; int x,y,n; event e; int cnt;
 task automatic tk(int k); y <= repeat(k) @(e) 5; endtask
 initial begin n=2; x=1;
  a <= repeat(n) @(posedge clk) '{3,4}; n=9; y = repeat(3) @(posedge clk) x+1; if ($time!=25||y!=2||a[1]!=4) $display("%%Error 1 %0t",$time);
  x <= repeat(0) @(posedge clk) 7; #1 if (x!=7) $display("%%Error 2 %0d", x);
  x <= repeat(-3) @(posedge clk) 8; #1 if (x!=8) $display("%%Error 3");
  tk(2); ->e; #1 if (y!=2) $display("%%Error 4"); ->e; #1 if (y!=5) $display("%%Error 5");
  x = repeat(2) @(e or posedge clk) 11; if (x!=11||$time!=45) $display("%%Error 6 %0t",$time);
  done::count++; end
endmodule

// Static members, and events passed to a task
class K_static; int a[2]; int q; static int sa[2]; static int ss; task go(int d, ref event e); a = #d '{d,d+1}; sa <= @e '{3,4}; endtask
 task g2(event e); ss <= @e 4; endtask  task g3(int d); sa <= #d '{7,8}; q <= #d 6; endtask endclass
module t_static; event e; K_static k; initial begin k=new; k.go(2,e); if (k.a[1]!=3) $display("%%Error 9"); #1 ->e; #1 if (K_static::sa[1]!=4) $display("%%Error 10 %p", K_static::sa);
 k.g2(e); #1 ->e; #1 if (K_static::ss!=4) $display("%%Error 11"); k.g3(2); #3 if (K_static::sa[1]!=8||k.q!=6) $display("%%Error 12"); done::count++; end
endmodule

// The same without a delay
class K_plain; int q; logic [99:0] w; task g3(int d); q <= d; w[d+:8] <= 8'h5; endtask endclass
module t_plain; K_plain k; initial begin k=new; k.g3(6); if (k.q!=0) $display("%%Error 1"); #1 if (k.q!=6||k.w[13:6]!=5) $display("%%Error 2"); done::count++; end
endmodule

// Members of other objects. The object is the one that the handle named when the statement ran
class B_objects; int q; string s; bit [15:0] h; endclass
class K_objects extends B_objects; int a[2]; task g3(int d); q <= #(d+1) 6; h[d+:4] <= #1 4'ha; endtask
 task g4(ref event e); s <= @e "x"; q <= @e 7; endtask endclass
module t_objects; bit e2; always #7 e2=!e2; event e; K_objects k, k2, l; initial begin k=new; k2=k; k.g3(2); #2 if (k.q!=0||k.h!=16'h28) $display("%%Error 1 %h",k.h); #2 if (k.q!=6) $display("%%Error 2");
 k.g4(e); #1 ->e; #1 if (k.s!="x"||k.q!=7) $display("%%Error 3");
 k.q <= #2 9; k.a[1] <= #2 4; k=new; #3 if (k2.q!=9||k.q!=0||k2.a[1]!=4||k.a[1]!=0) $display("%%Error 4 %0d %0d",k2.q,k.q);
 k2.q <= @e 10; k2.a[1] <= #1 6; k2.h[7:4] <= #1 4'h3; k2.q = #0 k2.q; l=k2; k2=null; #1 ->e; #1 if (l.q!=10||l.a[1]!=6||l.h!=16'h38) $display("%%Error 5 %0d", l.q);
 l.q = #1 77; l.h[3:0] = @(e2) 4'h1; if (l.q!=77||l.h!=16'h31) $display("%%Error 6 %h",l.h);
 done::count++; end
endmodule

module t;
  t_whole t_whole_i();
  t_mixed t_mixed_i();
  t_field t_field_i();
  t2_field t2_field_i();
  t_arrays t_arrays_i();
  t2_arrays t2_arrays_i();
  t_repeats t_repeats_i();
  t_static t_static_i();
  t_plain t_plain_i();
  t_objects t_objects_i();
  initial #1000 begin
    if (done::count == 10) $display("TIMEDSTORES_OK");
    else $display("%0d of 10 finished", done::count);
    $finish;
  end
endmodule
