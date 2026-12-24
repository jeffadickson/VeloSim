// Initial values of arrays declared in subroutines, blocks and constant functions.
module t;
  typedef int row_t[3];

  function automatic int sum(int base);
    int a[3] = '{base, base + 1, 7};
    int d[2:0] = '{0: 5, default: base};
    int m[2][2] = '{'{1, 2}, '{3, base}};
    a[0] += 10;
    return a[0] + a[1] + a[2] + d[2] + d[0] * 100 + m[1][1] * 1000 + m[0][1] * 10000;
  endfunction

  function int fixed_table(int i);
    int tab[4] = '{3, 1, 4, 1};
    fixed_table = tab[i];
  endfunction

  function automatic row_t scaled(int k);
    row_t r = '{k, 2 * k, 3 * k};
    return r;
  endfunction

  function automatic int items(int v[3], int q[$]);
    int n = 0;
    foreach (v[i]) n += (i + 1) * v[i];
    foreach (q[i]) n += 100 * q[i];
    return n;
  endfunction

  localparam int FOLDED = sum(2);

  initial begin
    automatic int b[2] = '{8, 9};
    row_t r;
    r = scaled(2);
    if (sum(2) != 22524) $stop;
    if (sum(2) != FOLDED) $stop;
    if (sum(2) != 22524) $stop;  // storage is new for every call
    if (fixed_table(0) != 3 || fixed_table(2) != 4) $stop;
    if (b[0] != 8 || b[1] != 9) $stop;
    if (r[0] != 2 || r[1] != 4 || r[2] != 6) $stop;
    if (items(scaled(1), '{1, 2}) != 14 + 300) $stop;
    $display("LOCALARRAYS_OK");
    $finish;
  end
endmodule
