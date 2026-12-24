// Slices and whole arrays whose axes run in different directions copy left to right.
module t;
  int a[1:0][0:1], b[1:0][1:0], c[0:3][1:0], d[1:0][0:1];
  int e[7:0], g[0:1], m[2:0];
  function automatic int join2(input int x[2]); return x[0] * 10 + x[1]; endfunction
  function automatic int join4(input int x[1:0][1:0]);
    return x[1][1] * 1000 + x[1][0] * 100 + x[0][1] * 10 + x[0][0];
  endfunction
  task automatic fill(output int x[2]); x = '{71, 72}; endtask
  task automatic bump(inout int x[2]); x[0] += 100; endtask
  task show(int w, int x, int y, int z);
    if (a[1][0] != w || a[1][1] != x || a[0][0] != y || a[0][1] != z) $stop;
  endtask
  initial begin
    b = '{'{1, 2}, '{3, 4}};
    c = '{'{1, 2}, '{3, 4}, '{5, 6}, '{7, 8}};
    a[1:0] = b[1:0]; show(1, 2, 3, 4);
    a = c[1:2]; show(3, 4, 5, 6);
    a[1:0] = c[2:3]; show(5, 6, 7, 8);
    d = b;
    if (d[1][0] != 1 || d[1][1] != 2 || d[0][0] != 3 || d[0][1] != 4) $stop;
    if (join4(c[0:1]) != 1234 || join4(b) != 1234 || join4(a) != 5678) $stop;
    foreach (e[i]) e[i] = i;
    if (join2(e[1:0]) != 10 || join2(e[5:4]) != 54 || join2(e[7:6]) != 76) $stop;
    fill(e[3:2]);
    if (e[3] != 71 || e[2] != 72) $stop;
    bump(e[3:2]);
    if (e[3] != 171 || e[2] != 72) $stop;
    g = e[1:0]; m[1:0] = e[6:5];
    if (g[0] != 1 || g[1] != 0 || m[1] != 6 || m[0] != 5 || m[2] != 0) $stop;
    $display("ROWSLICES_OK");
    $finish;
  end
endmodule
