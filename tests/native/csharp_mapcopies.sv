// A local associative array that starts with the value of another one, also with arrays as elements, IEEE 1800-2023 6.21 and 7.9.9.
module csharp_mapcopies;
  int m[int], rows[int][$]; string names[int]; int texts[string]; logic [15:0] parts[int][];
  function automatic int of(int k);
    int u[int] = m; int w[int] = '{8: 3}; int r[int][$] = rows;
    u[k + 1] = 9; r[3].push_back(1);
    return u.num() * 100 + u[k] * 10 + w[8] + r[3].size() * 1000;
  endfunction
  class C;
    int held[int];
    function new(); int u[int] = m; held = u; endfunction
    function int count(); int l[int][$] = rows; return l.num() * 10 + l[3].size(); endfunction
  endclass
  C c;
  initial begin
    m[3] = 4; m[7] = 5; texts["a"] = 1; names[2] = "xy"; rows[3] = '{1, 2}; rows[9] = '{4}; parts[7] = '{16'd6, 16'd7};
    for (int i = 0; i < 2; i++) begin
      automatic int u[int] = m; automatic int v[string] = texts; automatic string y[int] = names; automatic logic [15:0] p[int][] = parts;
      u[i] = 1; p[i] = '{16'(i)}; m[20 + i] = i;
      $display("%0d %0d %0d %s", u.num(), v.num(), y.num(), y[2]);
      foreach (p[a, b]) $display("p[%0d][%0d] = %0d", a, b, p[a][b]);
    end
    c = new;
    $display("%0d %0d %0d %0d %0d", of(3), of(3), rows[3].size(), c.held.num(), c.count());
    $finish;
  end
endmodule
