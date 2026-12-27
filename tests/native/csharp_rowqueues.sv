// A row of a fixed array, or a part of one, as the value of a queue or dynamic array (IEEE 1800-2023 7.6).
module csharp_rowqueues;
  int up[2][4] = '{'{1, 2, 3, 4}, '{5, 6, 7, 8}};
  int down[2][1:0] = '{'{1, 2}, '{5, 6}};
  string text[2][3:1] = '{'{"a", "b", "c"}, '{"d", "e", "f"}};
  int start[$] = up[1];
  int q[$], d[], nested[$][$], map[string][$], fixed[$][2];
  string s[$];
  int i = 1, k = 0, seen;

  class holder;
    int rows[2][3] = '{'{1, 2, 3}, '{5, 6, 7}};
    int list[$];
    function void take(int n);
      list = rows[n];
    endfunction
  endclass
  holder h;

  function automatic int code(int a[$]);
    return a.size() * 10 + a[0];
  endfunction

  always_comb begin
    automatic int t[$];
    t = up[k];
    seen = t.size() * 10 + t[1];
  end

  initial begin
    $display("%p", start);
    q = up[1];
    d = up[i - 1];
    $display("%p %p", q, d);
    q = up[1][1:2];
    d = new[4](up[0][2:3]);
    $display("%p %p", q, d);
    q = {q, up[0]};
    $display("%p", q);
    q = down[1];
    s = text[1];
    $display("%p %p", q, s);
    $display("%0d %0d", code(up[0]), code(up[1][2:3]));
    nested.push_back(up[1]);
    nested[0] = up[0];
    nested.push_back(up[1]);
    nested.insert(1, up[0][2:3]);
    map["a"] = up[1][0:1];
    fixed.push_back(down[1]);
    fixed.push_front(down[0]);
    $display("%p %p %p", nested, map["a"], fixed);
    h = new;
    h.take(1);
    $display("%p", h.list);
    h.list = h.rows[0];
    $display("%p", h.list);
    #1 $display("%0d", seen);
    k = 1;
    #1 $display("%0d", seen);
    up[1][1] = 9;
    #1 $display("%0d", seen);
    $finish;
  end
endmodule
