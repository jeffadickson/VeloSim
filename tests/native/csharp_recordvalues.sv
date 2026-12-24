// Structure patterns get their type from the target, wherever the structure is stored.
module t;
  typedef struct packed { logic [3:0] hi, lo; } pair_t;
  typedef struct { byte a; logic [3:0] b; pair_t p; } item_t;
  typedef struct { byte pre; item_t it[2]; item_t m[1:0][2]; pair_t q[2:0]; byte suf; } box_t;
  typedef struct { string name; int n; } named_t;
  class Holder; box_t f; item_t g[2]; endclass

  box_t x, z[2];
  item_t queue[$], dyn[];
  named_t names[$];
  Holder c;
  logic [55:0] bits;
  int i = 1, n;

  function automatic int code(item_t v); return v.a * 256 + v.p; endfunction
  function automatic string show(named_t v); return $sformatf("%s/%0d", v.name, v.n); endfunction
  task automatic set(output named_t v); v = '{n: 9, name: "set"}; endtask

  initial begin
    named_t local_name;
    x = '{default: 0};
    x.it[i] = '{p: 8'h77, a: 1, b: 2};
    if (x.it[1].a != 1 || x.it[1].b != 2 || x.it[1].p != 8'h77 || x.it[0].a != 0 || x.suf != 0) $stop;
    x.it = '{'{b: 1, a: 2, p: 3}, '{p: 4, b: 5, a: 6}};
    if (x.it[0].a != 2 || x.it[0].p != 3 || x.it[i].a != 6 || x.it[i].b != 5) $stop;
    x.m[1][0] = '{p: 8'h12, a: 8'h34, b: 5};
    x.m[0][i].p.lo = 4'hc;
    if (x.m[1][0].a != 8'h34 || x.m[0][1].p != 8'h0c || x.m[1][1].p != 0) $stop;
    x.q[2] = 8'h56; x.q[0].hi = 4'h9;
    n = 0;
    foreach (x.q[k]) n = n * 1000 + k * 256 + x.q[k];
    if (n != ((2 * 256 + 8'h56) * 1000 + 256) * 1000 + 8'h90) $stop;
    z[1].it[0] = '{p: 1, a: 2, b: 3};
    if (z[1].it[0].a != 2 || z[0].it[0].a != 0) $stop;

    queue = '{'{b: 1, a: 2, p: 3}};
    queue.push_back('{p: 4, b: 5, a: 6});
    queue[0] = '{p: 7, b: 8, a: 9};
    dyn = '{'{b: 1, a: 2, p: 3}, i == 1 ? '{p: 5, a: 4, b: 0} : '{p: 0, a: 0, b: 0}};
    if (queue.size() != 2 || code(queue[0]) != 9 * 256 + 7 || code(queue[1]) != 6 * 256 + 4) $stop;
    if (code(dyn[0]) != 2 * 256 + 3 || code(dyn[1]) != 4 * 256 + 5) $stop;
    if (code('{p: 1, b: 2, a: 3}) != 3 * 256 + 1) $stop;

    names.push_back('{n: 5, name: "five"});
    if (show(names[0]) != "five/5" || show('{n: 6, name: "six"}) != "six/6") $stop;
    set(local_name);
    if (show(local_name) != "set/9") $stop;

    c = new;
    c.f.it[1] = '{p: 8'h77, a: 1, b: 2};
    c.g[1] = '{p: 8'h78, a: 3, b: 4};
    if (code(c.f.it[1]) != 256 + 8'h77 || code(c.g[1]) != 3 * 256 + 8'h78) $stop;

    {>>{x.it}} = 48'h112334455667;
    bits = {>>{8'haa, x.it}};
    if (x.it[0].a != 8'h11 || x.it[0].b != 2 || x.it[0].p != 8'h33 || bits[47:40] != 8'h11) $stop;
    $display("RECORDVALUES_OK");
    $finish;
  end
endmodule
