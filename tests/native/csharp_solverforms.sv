// Constraint forms that no specialized plan covers.
package forms;
  class child; rand int x; rand bit [7:0] lo; endclass
  class req;
    typedef logic [38:0] line_t;
    typedef enum { A, B, C } kind_t;
    rand line_t addr; rand bit [3:0] n; rand kind_t kind;
    constraint rule { kind inside {A, B} -> addr % (2 << n) == 1; }
  endclass
  class window;
    rand int value; int unsigned low = 5; int high = 9, extra = 4;
    constraint bounds { value > int'(low) - 1; value <= high + extra; }
  endclass
  class word;
    rand int v; rand bit flag;
    constraint c { v ** 4'hf != 0; if (flag) soft v > 0; else v < 0; }
  endclass
  class chain;
    rand child rows[4]; rand bit [3:0] code[2], other[2];
    constraint c { foreach (rows[k]) if (k > 1) rows[k].x > rows[k-2].x; foreach (rows[k]) rows[k].x inside {[-100:100]}; }
    constraint u { unique {code}; {code[0] > 0}; other[1] > 13; }
    function new(); foreach (rows[i]) rows[i] = new; endfunction
  endclass
  class link;
    rand child c; rand int bound; rand int exponent; rand bit [8:0] answer;
    constraint k { bound > c.x; c.x inside {[-7:4], 9, [5:4], [bound:4]}; bound < 50; }
    constraint p { exponent inside {[-3:12]}; answer == 9'(2 ** exponent); }
    function new(); c = new; endfunction
  endclass
  class call;
    rand int a, b, c; int base = 40;
    virtual function int offset(int by); return base + by; endfunction
    constraint rule { c == offset(2); a inside {[offset(0):offset(9)]}; b == a * 2; }
  endclass
  class prefer;
    rand bit [7:0] a, b;
    constraint first { soft a == 3 && a > 1; }
    constraint second { b > a; }
  endclass
  class pool;
    rand int values[]; rand int fifo[$]; rand int index, selected;
    constraint size { values.size() == 4; }
    constraint pick { selected == fifo[index + 1]; index inside {[0:2]}; foreach (fifo[i]) fifo[i] == i * 11 + 5; }
    constraint each { foreach (values[i]) values[i] inside {[1:17]}; values[index] == 13; }
    function new(); fifo = '{4{0}}; endfunction
  endclass
  class weighted;
    bit enable = 1; rand bit [7:0] values[3]; rand int low, high; rand bit mode; rand int size, key;
    constraint limits { low inside {[1:10]}; !(high inside {[12:5]}); high inside {[5:12]}; }
    constraint d { foreach (values[k]) enable -> values[k] dist {0 := 1, [1:7] :/ k + 1}; }
    constraint m { if (mode) size dist {0 := 1, 255 := 3}; else size dist {0 := 3, 254 := 1, 0 := 1}; key > 1; key <= 20; 20 / (key + 1) == 2; }
  endclass
  class holder;
    static int fixed = 7; byte less = -3;
    function bit run(child r);
      return r.randomize() with { x == local::fixed + local::less; lo < 4; };
    endfunction
  endclass
endpackage
module t;
  import forms::*;
  int failures = 0;
  task check(bit ok, int line); if (!ok && failures++ < 9) $display("wrong at line %0d", line); endtask
  `define CHECK(ok) check(ok, `__LINE__);
  initial begin
    automatic req q = new; automatic window w = new; automatic word v = new; automatic chain c = new; automatic link l = new;
    automatic call f = new; automatic prefer p = new; automatic pool o = new; automatic weighted d = new; automatic holder h = new;
    automatic child pair[2]; automatic int i = 0, j = 1; automatic bit [1:0] signs = 0; automatic bit [255:0] seen = 0;
    foreach (pair[n]) pair[n] = new;
    repeat (30) begin
      `CHECK(q.randomize() with { kind == req::B; n == 4; } && q.addr % 32 == 1)
      `CHECK(w.randomize() && w.value >= 5 && w.value <= 13)
      `CHECK(v.randomize() && (v.flag ? v.v > 0 : v.v < 0)) signs[v.flag] = 1;
      `CHECK(c.randomize() && c.rows[2].x > c.rows[0].x && c.rows[3].x > c.rows[1].x)
      `CHECK(c.code[0] != c.code[1] && c.code[0] > 0 && c.other[1] > 13)
      `CHECK(l.randomize() && l.bound > l.c.x && l.bound < 50 && l.c.x inside {[-7:4], 9})
      `CHECK(l.answer == (l.exponent < 0 || l.exponent > 8 ? 0 : 1 << l.exponent))
      `CHECK(f.randomize() && f.c == 42 && f.a inside {[40:49]} && f.b == 2 * f.a)
      `CHECK(p.randomize() && p.a == 3 && p.b > 3)
      `CHECK(p.randomize() with { a > 100; soft b == 200; } && p.a > 100 && p.b == (p.a < 200 ? 200 : p.b) && p.b > p.a)
      `CHECK(o.randomize() && o.values.size() == 4 && o.values[o.index] == 13 && o.selected == o.index * 11 + 16)
      `CHECK(d.randomize() && d.high inside {[5:12]} && d.key inside {[6:9]} && d.values[0] < 8)
      `CHECK(d.mode ? d.size inside {0, 255} : d.size inside {0, 254})
      `CHECK(h.run(pair[0]) && pair[0].x == 4 && pair[0].lo < 4)
      `CHECK(pair[i].randomize() with { pair[j].x + 1 == x; lo dist {[0:9] := 1, 200 := 5}; } && pair[0].x == pair[1].x + 1)
      seen[pair[0].lo] = 1;
    end
    `CHECK(signs == 3) `CHECK(seen[200] && $countones(seen) > 3)
    if (failures == 0) $display("SOLVERFORMS_OK"); $finish;
  end
endmodule
