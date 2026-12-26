// Locators, item.index and ordering of fixed arrays use the declared indexes and start at the left bound (IEEE 1800-2023 7.12).
module t;
  int d[5:2], w[2:4]; string z[3:1]; int l[$]; string zz[$]; int e[$]; int s;
  bit signed [3:0] b[5:2];
  class c; rand bit [7:0] a[3:1]; int id; function new(int i); id = i; endfunction endclass
  c h[4:2]; c g[$]; c o = new(1);
  initial begin
    d = '{4,2,9,2}; w = '{10,20,30}; z = '{"b","a","b"}; b = '{-1,2,-3,4};
    foreach (h[i]) h[i] = new(i);
    l = d.find_index with (item == 2); $display("%p", l);
    l = d.find_first_index with (item == 2); $display("%p", l);
    l = d.find_last_index with (item == 2); $display("%p", l);
    l = d.find with (item > 2); $display("%p", l);
    l = d.find_first with (item > 2); $display("%p", l);
    l = w.find_index with (item > 10); $display("%p", l);
    l = d.unique_index with (item); $display("%p", l);
    l = z.find_index with (item == "b"); $display("%p", l);
    zz = z.find_first with (item != "c"); $display("%p", zz);
    g = h.find_first with (item.id < 4); $display("%0d", g[0].id);
    l = h.unique_index with (item.id > 3); $display("%p", l);
    s = d.sum with (item * item.index); $display("%0d", s);
    d.sort; $display("%p %0d", d, d[5]); d.rsort; $display("%p %0d", d, d[5]);
    b.sort; $display("%p", b);
    d.sort with (-item); $display("%p", d); d.sort with (item.index); $display("%p", d);
    z.sort; $display("%p", z);
    o.a = '{3,1,2}; o.a.sort; $display("%p", o.a); o.a.rsort with (item); $display("%p", o.a);
    l = o.a.find_index with (item < 3); $display("%p", l);
    $finish;
  end
endmodule
