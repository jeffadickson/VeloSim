// Stores to array members of objects whose value or index reads another array, and reads that
// do the same (IEEE 1800-2023 8.4, 7.4.5).
module csharp_objectarrays;
  typedef struct {
    int v[4];
    logic [7:0] tag;
  } rec;
  class item;
    int n[4];
    rec r[2];
    logic [3:0][7:0] p[2];
    int by_name[string];
    int q[$];
  endclass
  item h, g;
  rec s, ra[2];
  int arr[4], i;
  int count[string];

  task check(input int got, input int expected, input int line);
    if (got !== expected) $fatal(1, "line %0d: %0d, not %0d", line, got, expected);
  endtask

  initial begin
    h = new;
    g = new;
    i = 1;
    arr = '{3, 2, 1, 0};
    g.n = '{2, 3, 0, 1};
    h.n[0] = arr[0];
    h.n[1] = arr[i] + 10;
    h.n[arr[1]] = 22;
    h.n[g.n[1]] = g.n[0] + 40;
    check(h.n[0] * 1000000 + h.n[1] * 10000 + h.n[2] * 100 + h.n[3], 3122242, `__LINE__);
    check(g.n[0] * 1000 + g.n[1] * 100 + g.n[2] * 10 + g.n[3], 2301, `__LINE__);
    check(h.n[g.n[h.n[0]]], 12, `__LINE__);
    check(h.n[g.n[0]] + g.n[arr[i]], 22, `__LINE__);
    h.n[g.n[0]] += arr[0];
    check(h.n[2], 25, `__LINE__);
    h.n[arr[i]]++;
    check(h.n[2], 26, `__LINE__);

    ra[1].v = '{1, 2, 3, 4};
    ra[1].tag = 9;
    h.r[1] = ra[1];
    h.r[0] = ra[i];
    check(h.r[i].v[2] * 10 + h.r[0].tag, 39, `__LINE__);
    h.r[i].v[arr[0]] = 8;
    h.r[0].tag = 8'(arr[1]);
    check(h.r[1].v[3] * 10 + h.r[0].tag, 82, `__LINE__);
    s = h.r[1];
    arr = h.r[1].v;
    check(arr[3] + s.v[0], 9, `__LINE__);

    h.p[1][2] = 8'h55;
    h.p[i][0][7:4] = 4'(arr[2]);
    g.p[0] = h.p[1];
    check(int'(g.p[0]), 32'h00550030, `__LINE__);

    count["a"] = 5;
    h.by_name["x"] = count["a"];
    g.by_name["a"] = h.by_name["x"] + 1;
    h.q = '{1, 2, 3};
    h.q[1] = arr[3];
    check(h.by_name["x"] * 1000 + g.by_name["a"] * 100 + h.q[1] * 10 + h.q[2], 5683, `__LINE__);
    #1 h.n[3] = arr[0];
    h.n[2] <= arr[1] + g.n[1];
    #1 check(h.n[3] * 10 + h.n[2], 15, `__LINE__);
    $display("OBJECT_ARRAYS_OK");
    $finish;
  end
endmodule
