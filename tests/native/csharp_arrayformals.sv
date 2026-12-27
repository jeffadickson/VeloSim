// Arguments that are queues, dynamic arrays or maps of arrays (IEEE 1800-2023 13.5).
module csharp_arrayformals;
  typedef int pair[2];
  typedef pair pairs[$];

  class base;
    pairs kept;
    function new(input int a[$][2], input int m[string][2] = '{default: '{7, 8}});
      kept = a;
      kept.push_back(m["none"]);
    endfunction
    virtual function int pick(input int a[2][$]);
      return a[1][0];
    endfunction
    static function void copy(input int from[$][2], output int to[$][2]);
      to = from;
      to.push_back('{50, 60});
    endfunction
  endclass
  class derived extends base;
    function new();
      super.new('{'{1, 2}});
    endfunction
    virtual function int pick(input int a[2][$]);
      return a[1][1] * 10 + super.pick(a);
    endfunction
  endclass

  function automatic int typed(pairs q);
    return q[1][0] * 10 + q.size();
  endfunction
  function automatic int second(int m[string][2]);
    return m["a"][1];
  endfunction
  function automatic int sizes(int d[][], string s[$][$] = '{'{"a", "b"}, '{"c"}});
    return d.size() * 100 + d[0].size() * 10 + s[0].size();
  endfunction
  function automatic int total(int n, ref int q[$][2]);
    if (n == 0) return 0;
    return q[n - 1].sum() + total(n - 1, q);
  endfunction
  function automatic logic [99:0] wide(logic [99:0] q[$][2]);
    return q[0][0] + q[0][1];
  endfunction
  // The copy of an input belongs to the call, also to a nested one.
  function automatic void nest(input int q[$][2], inout int m[string][$], output int d[][3]);
    d = new[2];
    d[1][2] = q[0][1];
    m["sizes"].push_back(q.size());
    q.push_back('{0, 0});
    if (q.size() < 5) begin
      int unused[][3];
      nest(q, m, unused);
    end
  endfunction
  task automatic add(input int from[$][2], ref int to[$][2]);
    #1;
    foreach (from[i, j]) to[i][j] += from[i][j];
    #1;
    to.push_back(from[0]);
  endtask
  task kept(input int from[$][2], output int to[$][2]);
    #1;
    foreach (from[i, j]) from[i][j]++;
    to = from;
  endtask

  int v[$][2] = '{'{1, 2}, '{3, 4}};
  int w[$][2] = '{'{10, 20}, '{30, 40}};
  int map[string][2];
  int lists[string][$];
  int grid[][3];
  int rows[][];
  int sides[2][$] = '{'{1}, '{4, 5}};
  logic [99:0] big[$][2] = '{'{100'h1, 100'hf_0000_0000_0000_0000_0000_0000}};
  derived d;
  base b;

  initial begin
    $display("%0d", typed(v));
    map["a"] = '{4, 5};
    $display("%0d", second(map));
    rows = '{'{1, 2, 3}, '{4}};
    $display("%0d %0d", sizes(rows), sizes(rows, '{'{"x"}}));
    $display("%0d %h", total(2, v), wide(big));
    nest(v, lists, grid);
    $display("%0d %p %p", v.size(), lists["sizes"], grid);
    d = new;
    b = d;
    $display("%p %0d", b.kept, b.pick(sides));
    base::copy(v, b.kept);
    $display("%p", b.kept);
    kept(v, b.kept);
    $display("%p %p", v, b.kept);
    fork
      add(v, w);
      add(w, w);
    join
    $display("%p", w);
    $finish;
  end
endmodule
