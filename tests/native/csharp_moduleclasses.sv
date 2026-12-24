// Classes declared in a module: methods defined outside the class body (IEEE 1800-2023
// 8.24), and specializations of a class that extends another class of the same module.
module sub #(int W = 1) (output int sum);
  class k;
    int q;
    extern function new();
    extern task go(int d);
    extern virtual function int f();
  endclass
  function k::new(); q = W; endfunction
  task k::go(int d); #1 q += d; endtask
  function int k::f(); return q * 2; endfunction
  k o;
  initial begin
    o = new;
    o.go(3);
    sum = o.f();
  end
endmodule

module t;
  int a, b, errors;
  sub #(1) one(a);
  sub #(5) five(b);

  class base; int q; endclass
  class derived #(int N = 2) extends base;
    function int f(); return q + N; endfunction
  endclass
  class outer #(int N = 2);
    class inner extends base;
      function int f(); return q * 10; endfunction
    endclass
    inner i;
    extern function new();
  endclass
  function outer::new(); i = new; i.q = N; endfunction
  derived #(3) d;
  outer #(4) o;

  task check(int got, int want);
    if (got != want) begin $display("got %0d, expected %0d", got, want); errors++; end
  endtask

  if (1) begin : g
    class z; int v; extern function int two(); endclass
    function int z::two(); return v + 2; endfunction
    z y;
    initial begin y = new; y.v = 5; check(y.two(), 7); end
  end

  initial begin
    d = new; d.q = 4;
    check(d.f(), 7);
    o = new;
    check(o.i.f(), 40);
    #2 check(a, 8);
    check(b, 16);
    if (errors == 0) $display("MODULE_CLASSES_OK");
    $finish;
  end
endmodule
