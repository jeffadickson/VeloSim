// Automatic arrays start afresh whenever their block or subroutine is entered.
module csharp_blockarrays;
  function automatic int f(input int v);
    int a [0:3];
    if (v[0]) a[1] = v;
    return a[1];
  endfunction
  initial begin
    for (int n = 0; n < 6; n++) begin
      automatic int q [2]; automatic int d[]; automatic int u[$]; automatic string s; automatic int k; automatic struct {int a; int b;} st;
      if (n[1]) begin q[0] = n; d = new[n]; u.push_back(n); s = "x"; k = n; st.a = n; end
      $display("%0d %0d %0d %0d '%s' %0d %0d", f(n), q[0], d.size(), u.size(), s, k, st.a);
      begin automatic int z [2][2]; if (n == 2) z[1][1] = 9; $display("%0d", z[1][1]); end
    end
    begin for (int i = 0; i < 2; i++) begin automatic byte big [70000]; $display("%0d", big[69999]); big[69999] = 7; end end
    $finish;
  end
  task automatic tk(input int v); int b[3]; for (int i = 0; i < 2; i++) begin int c [2]; $write("%0d ", c[1]); c[1] = v; end if (v == 1) b[0] = 5; $display("%0d", b[0]); endtask
  initial begin tk(1); tk(2); end
endmodule
