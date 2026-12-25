// A function that calls itself and discards the result. Inside the function its name is also
// the variable that holds the result (IEEE 1800-2023 13.4.1).
module csharp_discardedrecursion;
  int log = 0;
  function automatic int f(input int n);
    log += n;
    if (n > 0) void'(f(n - 1));
    return n;
  endfunction
  function automatic int g(input int n);
    if (n > 1) void'(g(.n(n / 2)));
    log += 100;
    g = n;
  endfunction
  class counter;
    int s;
    function int h(int n);
      s += n;
      if (n > 0) void'(h(n - 1));
      return s;
    endfunction
  endclass
  initial begin
    counter o;
    o = new;
    void'(f(4));
    if (log != 10) $fatal(1, "f %0d", log);
    void'(g(8));
    if (log != 410) $fatal(1, "g %0d", log);
    if (o.h(3) != 6) $fatal(1, "h %0d", o.s);
    $display("DISCARDED_RECURSION_OK");
    $finish;
  end
endmodule
