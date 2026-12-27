// The enumeration that a call returns: its label with %p, name(), next() and the others
package pk; typedef enum logic [2:0] {RED = 1, GREEN = 3, BLUE = 6} colour; function automatic colour mix(int k); return k > 2 ? BLUE : GREEN; endfunction endpackage
module t;
  typedef enum {A, B, C} e;
  class c;
    e v = B; static int calls;
    function e f(int i); calls++; return e'(i); endfunction
    static function e s(); return C; endfunction
    function string g(); return {f(1).name(), this.f(2).name(), s().name()}; endfunction
    virtual function pk::colour paint(); return pk::RED; endfunction
  endclass
  class d extends c; virtual function pk::colour paint(); return pk::BLUE; endfunction endclass
  function automatic e pick(int k); return e'(k); endfunction
  function automatic e fixed(); return B; endfunction
  function automatic c self(c x); return x; endfunction
  c o; d p; e q[$] = '{C, B, A}; int one = 1; string text; process me;
  initial begin
    o = new; p = new; me = process::self();
    $display("%p %p %p %p", fixed(), pick(2), pick(one), pk::mix(5));
    $display("%s %s %s %s", fixed().name(), pick(2).name(), pick(one).name(), pk::mix(one).name());
    $display("%s %s %s %s", o.f(one).name(), c::s().name(), o.g(), self(o).v.name());
    $display("%0d %s %0d %0d %0d", o.f(0).next(), o.f(0).next().name(), pick(one).prev(), pick(2).last(), pick(0).num());
    $display("%0d", c::calls);
    o = p; text = o.paint().name(); $display("%s %s %s", text, o.paint().next().name(), o.paint().prev(2).name());
    $display("%s %s %0d", q.pop_front().name(), q.pop_back().name(), q.size());
    $display("%s %p", me.status().name(), me.status());
    $display("[%s]", pick(7).name());
    if (fixed().name() == "B" && $sformatf("%p", fixed()) == "B") $display("%0d %0d", fixed(), fixed() + 1);
    $finish;
  end
endmodule
