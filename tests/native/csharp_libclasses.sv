// Calls, defaults and processes in the forms a class library uses.
`define CHECK(got, want) if ((got) != (want)) begin $display("%0d: got %0d, expected %0d", `__LINE__, got, want); fails++; end
package lib;
  int fails;
  typedef struct { string name; int value; } pair;
  class node;
    int id; node next; static int made;
    function new(int id = 0); this.id = id; made++; endfunction
    function int depth(int limit); if (next == null || limit == 0) return 1; return next.depth(limit - 1) + 1; endfunction
  endclass
  class pool #(type T = int);
    typedef T queue_t[$];
    queue_t items; int fallback = 40; string label = "pool";
    function int default_value(); return fallback + 2; endfunction
    // The default reads the object that the method is called on.
    virtual function int offer(int value = default_value(), string who = label); return value + who.len(); endfunction
    function void copy_to(output queue_t result); result = items; endfunction
    function queue_t all(); return items; endfunction
  endclass
  class extended extends pool #(node);
    function int total(); node list[$] = all(); total = 0; foreach (list[i]) total += list[i].id; endfunction
  endclass
  class starter;
    int seen[$];
    // The children read and write the variables of a call that has returned.
    function void start(int base);
      int step = base; string tag = "child";
      fork
        begin #1; step += 1; seen.push_back(step); if (tag != "changed later") fails++; end
        begin #2; step += 10; seen.push_back(step); end
      join_none
      step = base * 2; tag = "changed later";
    endfunction
  endclass
  function automatic string trimmed(string text); while (text.len() > 3) text = text.substr(1, text.len() - 1); return text; endfunction
  function automatic int walk(node at); walk = 0; while (at != null) begin walk += at.id; at = at.next; end endfunction
  function automatic pair pick(bit first, pair a, pair b); pair r; r = first ? a : b; return r; endfunction
  function int factorial(int n); return n < 2 ? 1 : n * factorial(n - 1); endfunction
endpackage
module t;
  import lib::*;
  logic clk = 0; int stamps[$];
  always #5 clk = ~clk;
  // A static variable of a task that an event control and a nonblocking assignment share.
  task pulse(output int when_); int mark; mark = 0; mark <= #3 7; @(mark); when_ = int'($time) * 10 + mark; endtask
  initial begin
    node a, b; extended e; pool #(node) p; starter s; pair x, y; node copy[$]; string word; int when_;
    a = new(5); b = new(7); a.next = b;
    `CHECK(a.depth(4), 2) `CHECK(walk(a), 12) `CHECK(a.id, 5) `CHECK(node::made, 2) `CHECK(factorial(5), 120)
    word = "abcdefghijklm"; if (trimmed(word) != "klm" || word != "abcdefghijklm") begin $display("written input: %s", word); fails++; end
    e = new; e.items.push_back(a); e.items.push_back(b); e.copy_to(copy);
    `CHECK(e.total(), 12) `CHECK(copy.size(), 2) `CHECK(copy[1].id, 7)
    e.fallback = 10; e.label = "extended"; p = e;
    `CHECK(e.offer(), 20) `CHECK(p.offer(1), 9) `CHECK(p.offer(.who("ab")), 14)
    x = '{"first", 1}; y = '{"second", 2}; x = pick(0, x, y);
    if (x.name != "second" || x.value != 2) begin $display("picked %s", x.name); fails++; end
    s = new; s.start(10); #5;
    `CHECK(s.seen.size(), 2) `CHECK(s.seen[0], 21) `CHECK(s.seen[1], 31)
    pulse(when_); `CHECK(when_, 87)
    if (fails == 0) $display("LIBCLASSES_OK");
    $finish;
  end
endmodule
