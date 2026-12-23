// Rows of multidimensional fixed arrays as subroutine arguments, in every direction.
module t;
  int a[4][3][2];
  int m[3:0];
  int q[1:0][2:0][1:0];
  int i;
  bit bad;
  function automatic int pair(input int v[2]); return v[0] * 1000 + v[1]; endfunction
  function automatic int grid(input int v[3][2]); return v[2][1] * 1000 + v[0][1]; endfunction
  function automatic int four(input int v[4]); return v[0] * 1000 + v[1] * 100 + v[2] * 10 + v[3]; endfunction
  function automatic void set_pair(output int v[2]); v[0] = 7; v[1] = 8; endfunction
  function automatic void set_four(output int v[4]); for (int k = 0; k < 4; k++) v[k] = k + 1; endfunction
  function automatic int bump(inout int v[2]); v[0]++; v[1]++; return v[0]; endfunction
  task automatic change(inout int v[3][2]); v[1][1] = v[1][0] + 99; endtask
  task check(input int act, input int exp);
    if (act != exp) begin bad = 1; $display("FAIL %0d expected %0d", act, exp); end
  endtask
  initial begin
    foreach (a[x, y, z]) a[x][y][z] = x * 100 + y * 10 + z;
    foreach (q[x, y, z]) q[x][y][z] = x * 100 + y * 10 + z;
    i = 2;
    check(pair(a[2][1]), 210211);
    check(pair(a[i][i - 1]), 210211);
    check(grid(a[1]), 121101);
    check(grid(q[1]), 100120);  // Elements match left to right, not by index.
    set_pair(a[3][2]);
    check(a[3][2][0], 7); check(a[3][2][1], 8); check(a[3][1][1], 311);
    change(a[i]);
    check(a[2][1][1], 309); check(a[2][0][1], 201);
    check(bump(a[0][1]), 11); check(a[0][1][1], 12);
    m = '{1, 2, 3, 4};
    check(four(m), 1234);
    m = '{0, 0, 0, 0};
    set_four(m);
    check(m[3], 1); check(m[0], 4);
    i = 9;  // An invalid row reads defaults and ignores writes.
    check(pair(a[i][1]), 0);
    set_pair(a[i][0]);
    check(a[3][0][0], 300);
    if (!bad) $write("ROWARGS_OK");
    $finish;
  end
endmodule
