// Forms that larger UVM testbenches use: names of a base class in a package, the end of a queue in an object, slices of object
// queues, foreach over text, and routines that wait while they hold arrays, loop counters and wide variables.
`define CHECK(ok) if (!(ok)) begin $display("line %0d failed", `__LINE__); fails++; end
package lib;
  int fails;
  virtual class catcher;
    typedef enum {UNKNOWN, THROW, CAUGHT} action_e;
    pure virtual function action_e catch_it(int n);
  endclass
  class item; int id; string names[$]; function new(int n = 0); id = n; endfunction task wait_for(int n); #(n) id += n; endtask endclass
endpackage
package user;
  import lib::*;
  class quiet extends catcher; virtual function action_e catch_it(int n); if (n == 1) return CAUGHT; return THROW; endfunction endclass
  class holder; item items[$]; int numbers[$]; item one; item named[string]; string text = "xyz";
    function void cut(); items = items[0:items.size()-2]; numbers = numbers[0:$-1]; endfunction
  endclass
  function automatic string spread(string value); spread = ""; foreach (value[i]) spread = {spread, value[i], "."}; endfunction
endpackage
module t; import lib::*; import user::*;
  class worker;
    int id; string trace;
    task count(int a[2]); foreach (a[i]) begin #5; trace = {trace, $sformatf("%0d@%0t ", i, $time)}; end endtask
    task wide(bit [231:0] start); bit [231:0] v; bit [511:0] w; v = start; w = {start, start}; #1 v += 1; w[511:500] = 1; `CHECK(v == start + 1 && w[231:0] == start) endtask
    task arrays(int base);
      item many[3]; int a[4]; bit [15:0] w = 16'habcd; int q[$] = '{5, 6, 7}; int m[string]; int lo = 4, total;
      foreach (many[i]) many[i] = new(i);
      foreach (many[i]) fork automatic int k = i; many[k].wait_for(10 * (k + 1)); join_none
      foreach (a[i]) a[i] = base + i;
      m["x"] = 9;
      fork
        begin #5 a[1] = 50; w[3:0] = 1; q[0] = 1; m["y"] = 2; end
        begin #3 `CHECK(a[2] == base + 2 && w[7:4] == 'hc && q[1] == 6 && m["x"] == 9 && w[lo +: 4] == 'hc) end
      join
      `CHECK(a[1] == 50 && w == 16'habc1 && q[0] == 1 && m["y"] == 2)
      wait fork;
      foreach (many[i]) total += many[i].id;
      `CHECK(total == 63)
    endtask
  endclass
  task automatic counts(int n, output int seen); int a[3]; seen = 0; foreach (a[i]) begin #2; seen += n; end endtask
  function automatic int nested(int n); int a[2]; nested = 0; foreach (a[i]) if (n > 0) nested += 1 + nested(n - 1); endfunction
  initial begin
    quiet c = new; holder h = new, all[2]; item part[$]; worker x = new, y = new; string s = "abc", got; int none[2], p, q;
    `CHECK(c.catch_it(1) == 2 && c.catch_it(0) == 1)
    for (int i = 0; i < 4; i++) begin automatic item n = new(i); h.items.push_back(n); h.numbers.push_back(10 * i); end
    part = h.items[1:2]; `CHECK(part.size() == 2 && part[0].id == 1 && part[1] == h.items[2])
    `CHECK(h.items[$].id == 3 && h.numbers[$] == 30 && h.numbers[$-1] == 20)
    h.items[$].names.push_back("a"); h.items[$].names.push_back("b"); `CHECK(h.items[$].names[$] == "b" && h.items[3].names[$-1] == "a")
    h.one = h.items[$]; h.named["k"] = h.items[3]; all[1] = h; `CHECK(h.one.names[$] == "b" && h.named["k"].names[$] == "b" && all[1].items[$].id == 3)
    h.cut(); `CHECK(h.items.size() == 3 && h.numbers.size() == 3) h.items = h.items[1:$]; `CHECK(h.items.size() == 2 && h.items[0].id == 1)
    h.numbers[$] = 4; `CHECK(h.numbers[2] == 4)
    `CHECK(spread("hand written") == "h.a.n.d. .w.r.i.t.t.e.n.") foreach (s[i]) got = {got, s[i]}; foreach (h.text[i]) got = {got, h.text[i]}; `CHECK(got == "abcxyz")
    `CHECK(h.text[1] == "y" && h.one.names[$][0] == "b") h.text[2] = "!"; h.text[9] = "?"; all[1].text[0] = "("; `CHECK(h.text == "(y!")
    fork x.count(none); #2 y.count(none); join
    `CHECK(x.trace == "0@5 1@10 " && y.trace == "0@7 1@12 ")
    fork counts(1, p); #1 counts(10, q); join `CHECK(p == 3 && q == 30 && nested(3) == 14)
    for (int i = 0; i < 8; i++) fork automatic int k = i; x.wide(232'(k) << 200); join_none
    wait fork;
    fork x.arrays(0); y.arrays(20); join
    if (fails == 0) $display("LIBFORKS_OK");
    $finish;
  end
endmodule
