// Nonblocking assignments to strings, handles, events, records and whole arrays wait for the NBA region.
class Item;
  typedef struct packed { bit [7:0] hi; bit [7:0] lo; } pair_t;
  int v;
  real r;
  string n;
  pair_t p;
  Item next;
  static string shared;
  function new(int x); v = x; endfunction
  task set(int x, string s);
    v <= x; n <= s; next <= this; shared <= s;
  endtask
endclass

module t;
  bit clk;
  always #5 clk = ~clk;
  typedef struct { string n; int k; real r; Item h; } rec_t;
  int fails;
  string s, piped, names[2], grid[2][2], copy[2];
  rec_t rec, other, recs[2];
  Item h, k, kept, items[2];
  int q[$], dyn[], fixedi[3];
  real reals[2];
  event e1, e2;
  int i, woke;
  bit [7:0] cyc;

  function automatic void chk(string what, bit ok);
    if (!ok) begin fails++; $display("FAIL %s cycle %0d", what, cyc); end
  endfunction

  always @(e2) woke++;

  // A pipeline of strings: each stage sees the value from before the edge.
  always @(posedge clk) begin
    s <= $sformatf("c%0d", cyc);
    piped <= s;
    if (cyc > 1) chk("pipe", s == $sformatf("c%0d", cyc - 1) && piped == (cyc == 2 ? "" : $sformatf("c%0d", cyc - 2)) || cyc == 2);
  end

  always @(posedge clk) begin
    cyc <= cyc + 1;
    case (cyc)
      1: begin
        h = new(1); k = new(2);
        names[0] = "old"; names[0] <= "new"; i = 1; grid[i][0] <= "g"; i = 0;
        rec.n = "old"; rec.k = 4; rec.n <= "new"; rec.k <= 5; rec.r <= 1.5; rec.h <= k;
        recs[1].n <= "r1"; recs[7].n <= "outside"; names[i + 5] <= "outside";
        kept <= h; items[1] <= k;
        q = '{1, 2}; q <= '{7, 8, 9}; dyn <= '{4, 5}; fixedi <= '{default: 12}; reals <= '{0.5, 2.5};
        copy <= '{"a", "b"};
        chk("held names", names[0] == "old" && grid[1][0] == "");
        chk("held rec", rec.n == "old" && rec.k == 4 && rec.r == 0.0 && rec.h == null && recs[1].n == "");
        chk("held handles", kept == null && items[1] == null);
        chk("held arrays", q.size == 2 && q[0] == 1 && dyn.size == 0 && fixedi[0] == 0 && reals[1] == 0.0 && copy[0] == "");
      end
      2: begin
        chk("names", names[0] == "new" && grid[1][0] == "g" && grid[0][0] == "" && names[1] == "");
        chk("rec", rec.n == "new" && rec.k == 5 && rec.r == 1.5 && rec.h == k && recs[1].n == "r1" && recs[0].n == "");
        chk("handles", kept == h && items[1] == k);
        chk("arrays", q.size == 3 && q[2] == 9 && dyn.size == 2 && dyn[1] == 5 && fixedi[2] == 12 && reals[1] == 2.5 && copy[1] == "b");
        // The last write to one destination wins, and other members are untouched.
        rec.n <= "first"; rec.n <= "second"; other = rec; recs[0] <= other; other.n = "changed";
        h.set(21, "task"); h.p <= 16'h1234; h.p.lo <= 8'h56; h.r <= 0.25;
        chk("held members", h.v == 1 && h.n == "" && h.next == null && Item::shared == "" && h.p == 0 && h.r == 0.0);
        k.v <= 30; kept = k; k = null; // The object outlives the variable.
        e2 <= e1;
      end
      3: begin
        chk("last", rec.n == "second" && recs[0].n == "new" && recs[0].k == 5);
        chk("members", h.v == 21 && h.n == "task" && h.next == h && Item::shared == "task" && h.p == 16'h1256 && h.r == 0.25);
        chk("object", kept.v == 30);
        chk("event", e1 == e2);
        // A blocking write after the nonblocking one does not cancel it.
        names[1] <= "late"; names[1] = "early";
        chk("early", names[1] == "early");
      end
      4: chk("late", names[1] == "late");
      5: begin
        if (fails == 0) $display("OBJECT_NBA_OK");
        $finish;
      end
      default: ;
    endcase
  end
endmodule
