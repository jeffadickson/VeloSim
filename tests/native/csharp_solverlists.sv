// randomize with a list of variables, array sums, class array initializers and process::self() before time 0.
module t;
  class Leaf;
    rand int v; int hooks;
    constraint c { v inside {[1:9]}; }
    function void pre_randomize(); hooks++; endfunction
  endclass
  class Base; int hidden; endclass
  class Lists extends Base;
    rand int a, b; rand Leaf leaf; int s = 5; randc bit [3:0] r; rand bit [2:0] arr[]; int pre;
    constraint o { a dist {[1:20] := 1, 30 :/ 2}; a <= b -> b < 100; b > a; }
    constraint l { s inside {[0:7]}; hidden != s; }
    constraint z { r < 13; leaf.v + a > 0; arr.size() < 4; }
    function new(); leaf = new; b = 200; a = 3; endfunction
    function void pre_randomize(); pre++; endfunction
    function bit own(); return randomize(r); endfunction
  endclass
  class Sums;
    rand int data[4]; rand bit [7:0] b[]; rand bit [3:0] small_[3];
    constraint c { b.size() == 5; b.sum() with (int'(item)) == 300; data.sum() == 10; foreach (data[i]) data[i] inside {[0:9]}; }
    constraint d { b.sum() with ((item.index == 2) ? item : 0) == 9; small_.xor() == 5; small_.or() == 7; }
  endclass
  class Init;
    int d[string] = '{default:7}; int e[string] = '{"a":1, "b":2}; byte q[$] = '{1, 2, 3}; string s[2] = '{"x", "y"};
    bit [7:0] f[3] = '{default:5}; int m[int] = '{1:5, default:9};
    function new(); d["z"] = d["q"] + 1; endfunction
  endclass
  class Early;
    static process first = look();
    static function process look(); return process::self(); endfunction
  endclass
  int failures = 0;
  task check(bit ok, int line); if (!ok && failures++ < 9) $display("wrong at line %0d", line); endtask
  `define CHECK(ok) check(ok, `__LINE__);
  initial begin
    automatic Lists c = new; automatic Sums n = new; automatic Init i = new; automatic process now = process::self();
    automatic int a, b, seen = 0; automatic bit moved = 0;
    c.leaf.v = 77;
    `CHECK(!c.randomize(null)) c.b = 90; `CHECK(c.randomize(null) && c.a == 3 && c.b == 90 && c.pre == 2)
    repeat (40) begin
      a = c.a; b = c.b;
      `CHECK(c.randomize(a) && c.b == b && c.a < c.b && c.leaf.v == 77 && c.leaf.hooks == 0)
      `CHECK(c.randomize(s) && c.s <= 7 && c.hidden != c.s) moved |= c.s != 5;
      `CHECK(c.randomize(hidden, b) with { hidden inside {[1:3]}; b == a + 1; } && c.b == c.a + 1 && c.hidden inside {[1:3]} && c.hidden != c.s)
      a = c.a;
      `CHECK(!(c.randomize(a) with { b == 500; }) && c.a == a)
      `CHECK(c.randomize(arr) && c.arr.size() < 4)
      `CHECK(n.randomize() && n.data[0] + n.data[1] + n.data[2] + n.data[3] == 10 && n.b[2] == 9)
      `CHECK(n.b.size() == 5 && int'(n.b[0]) + n.b[1] + n.b[2] + n.b[3] + n.b[4] == 300)
      `CHECK((n.small_[0] ^ n.small_[1] ^ n.small_[2]) == 5 && (n.small_[0] | n.small_[1] | n.small_[2]) == 7)
    end
    repeat (13) begin `CHECK(c.own() && !seen[c.r]) seen[c.r] = 1; end
    `CHECK(seen == 'h1fff && moved)
    `CHECK(i.d["z"] == 8 && i.d["n"] == 7 && i.d.size() == 1 && i.e["b"] == 2 && i.q.size() == 3 && i.q[2] == 3)
    `CHECK(i.s[1] == "y" && i.f[2] == 5 && i.m[1] == 5 && i.m[4] == 9)
    `CHECK(Early::first == null && now != null)
    if (failures == 0) $display("SOLVERLISTS_OK"); $finish;
  end
endmodule
