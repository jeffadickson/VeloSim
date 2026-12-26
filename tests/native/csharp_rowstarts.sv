// Arrays of arrays: start values, patterns with one item or a repetition, copies between variables and fields,
// text, streams, sizes, and stores with an index that doesn't exist.
module csharp_rowstarts;
  typedef string words[3:2];
  typedef struct packed {logic [7:0] a; logic [3:0] b;} r_t;
  int st[2][$] = '{'{1, 2}, '{}};
  int sd[1:0][$] = '{'{1}, '{2, 3}};
  int rp[3][] = '{3{'{4, 5}}};
  int r2[$][2] = '{'{1, 2}, '{3, 4}};
  int rr[2:0][$] = '{3{'{1}}};
  int dd[][] = '{'{7}, '{8, 9}};
  int copy[][];
  string ss[$][] = '{'{"a", "b"}, '{"c"}};
  r_t rs[$][$] = '{'{'{8'h12, 4'h3}}, '{'{8'h45, 4'h6}, '{b: 4'h1, a: 8'hff}}};
  logic [95:0] ws[$][$] = '{'{96'd1 << 90}, '{}};
  int deep[$][2][$];
  words q[$];
  int m[$][2:0], k[3:0][$], outside = 5, calls;
  class c; int own[][]; int list[$][$]; endclass
  c h = new;
  function automatic int next(); return ++calls; endfunction
  function automatic int total(int n);
    int loc[$][$] = '{'{n}, '{n + 1, 7}};
    static int kept[$][$] = '{'{6}, '{}};
    kept[1].push_back(n);
    foreach (loc[i, j]) total += loc[i][j];
    foreach (kept[i, j]) total += 100 * kept[i][j];
  endfunction
  initial begin
    automatic int loc[$][$] = '{'{9}, '{8, 7}};
    $display("%p %p %p", st, sd, rp); $display("%p %p %p", r2, rr, dd); $display("%p %p %p", ss, rs, ws); $display("%p", loc);
    $display("%0d %0d", total(1), total(2));
    $display("%0d %0d %0d %0d", $bits(st), $bits(rr), $bits(rr[0]), $bits(ss));
    $display("%h %h", {>>{sd}}, {<<8{sd}});
    q.push_back('{"x", "y"}); $display("%p %p %s", q, q[0], q[0][3]);
    m = '{'{1, 2, 3}}; k[3] = '{1}; k[0] = '{4, 5}; $display("%p %p %p", m, m[0], k);
    m[1][outside] = 1; $display("%0d", m.size); m[1][1] = 5; $display("%p", m); m[3][1] = 1; $display("%0d", m.size);
    deep[0][outside][0] = 1; deep[0][1][1] = 1; $display("%0d", deep.size); deep[0][1][0] = 3; deep[0][1][1] = 4; $display("%p", deep);
    copy = dd; dd[0][0] = 70; $display("%p %p", copy, dd);
    copy = '{2{'{next()}}}; $display("%p %0d", copy, calls); copy = '{2{'{}}}; $display("%p", copy); copy = '{'{1}}; $display("%p", copy);
    h.own = dd; h.own[1][0] = 80; copy = h.own; $display("%p %p", copy, dd); h.list = loc; h.list[0].push_back(1); loc = h.list; $display("%p", loc);
    loc = {loc, '{5}}; loc.push_back('{6}); loc.push_front('{}); $display("%p", loc);
    $finish;
  end
endmodule
