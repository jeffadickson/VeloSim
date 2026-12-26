// Arguments by reference in the processes of a fork ... join.
package done; int count; endpackage

// Arrays
module t_arrays;
  int g[4]; int q[$]; int d[];
  task automatic fill(ref int a[4], input int k);
    fork
      begin #1 a[0] = k; end
      begin #2 a[1] = a[0]+1; end
      for (int i=2;i<4;i++) begin automatic int j=i; #3 a[j] = k+j; end
    join
  endtask
  task automatic fq(ref int a[$]); fork begin #1 a.push_back(7); end begin #2 a.push_back(8); end join endtask
  task automatic fd(ref int a[]); fork begin #1 a[1]=9; end join endtask
  task automatic outer(int k); int l[4]; fill(l,k); if (l[0]!=k||l[1]!=k+1||l[2]!=k+2||l[3]!=k+3) $display("%%Error l %p", l); endtask
  initial begin
    fill(g,10); if (g[0]!=10||g[1]!=11||g[2]!=12||g[3]!=13) $display("%%Error g %p", g);
    fq(q); if (q.size()!=2||q[0]!=7||q[1]!=8) $display("%%Error q %p", q);
    d=new[2]; fd(d); if (d[1]!=9) $display("%%Error d");
    fork outer(20); outer(40); join
    done::count++;
  end
endmodule

// Variables and strings
module t_scalars;
  int g; string s; 
  task automatic f(ref int a, input int k, ref string s); fork begin #1 a = k; end begin #2 a += 1; s="x"; end join endtask
  task automatic o(int k); int l; string z; f(l,k,z); if (l!=k+1||z!="x") $display("%%Error l %0d",l); endtask
  initial begin f(g,4,s); if (g!=5||s!="x") $display("%%Error"); fork o(1); o(2); join done::count++; end
endmodule

// ref static outlives the call. Initializers in the fork read any argument
module t_static; int x;
 task automatic f(ref int a, ref static int s, ref int b[2], input int i); fork automatic int c=a+b[1]; #1 s=c+i; begin #2 s+=1; end join_none endtask
 task automatic g(ref int a, ref int b[2]); fork #1 a=1; #2 b[0]=3; join endtask
 initial begin int l; int m[2]; m[1]=2; l=5; f(l,x,m,1); #3 if (x!=9) $display("bad %0d",x); g(l,m); if (l!=1||m[0]!=3) $display("bad2"); done::count++; end endmodule

module t;
  t_arrays t_arrays_i();
  t_scalars t_scalars_i();
  t_static t_static_i();
  initial #1000 begin
    if (done::count == 3) $display("FORKREFS_OK");
    else $display("%0d of 3 finished", done::count);
    $finish;
  end
endmodule
