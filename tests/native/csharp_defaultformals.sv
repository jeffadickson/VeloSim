// A default argument may use the formals that come before it.
package shapes;
  class Base;
    int offset = 5;
    function int three(int a, int b = a + 1, int c = (a == 1) ? b : offset);
      return a * 10000 + b * 100 + c;
    endfunction
    virtual function int area(int a, int b = a * 2);
      return a + b;
    endfunction
    static function int shifted(int a, int b = a + 3);
      return b;
    endfunction
    function string label(string name, string full = {name, "_x"});
      return full;
    endfunction
    task later(output int o, input int a, int b = a + offset);
      #1 o = b;
    endtask
  endclass
  class Wide extends Base;
    virtual function int area(int a, int b = a * 3);
      return 1000 + a + b;
    endfunction
    function int own(int k);
      return three(k) + super.area(k);
    endfunction
  endclass
endpackage

module t;
  import shapes::*;
  function automatic int join2(int a, int b = a + 1);
    return a * 100 + b;
  endfunction
  function int nested(int a, int b = join2(a));
    return b;
  endfunction
  // The value is converted to the type of the formal before the default uses it.
  function automatic int narrow(logic [3:0] a, int b = a + 1);
    return b;
  endfunction
  function automatic int slice(logic [15:0] a, logic [7:0] b = a[15:8]);
    return b;
  endfunction
  task square(input int a, output int o, input int b = a * a);
    o = b;
  endtask
  function automatic void add(int a, ref int r, input int b = a + r);
    r = b;
  endfunction

  int v, failures;
  Base c;
  Wide w;

  function automatic void check(int got, int expected, int line);
    if (got != expected) begin
      $display("line %0d: %0d, expected %0d", line, got, expected);
      failures++;
    end
  endfunction

  initial begin
    w = new;
    c = new;
    check(join2(4), 405, `__LINE__);
    check(join2(4, 9), 409, `__LINE__);
    check(nested(4), 405, `__LINE__);
    check(narrow(18), 3, `__LINE__);
    check(slice(16'hab12), 'hab, `__LINE__);
    square(5, v);
    check(v, 25, `__LINE__);
    v = 3;
    add(4, v);
    check(v, 7, `__LINE__);
    check(c.three(1), 10202, `__LINE__);
    check(c.three(2), 20305, `__LINE__);
    check(c.three(.a(3), .c(1)), 30401, `__LINE__);
    check(c.area(5), 15, `__LINE__);
    check(w.area(5), 1020, `__LINE__);
    check(w.own(2), 20305 + 6, `__LINE__);
    c = w;
    check(c.area(5), 1015, `__LINE__);
    check(Base::shifted(4), 7, `__LINE__);
    if (c.label("ab") != "ab_x") failures++;
    c.offset = 9;
    c.later(v, 3);
    check(v, 12, `__LINE__);
    if (failures == 0) $display("DEFAULT_FORMALS_OK");
    $finish;
  end
endmodule
