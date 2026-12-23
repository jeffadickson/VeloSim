// Arguments are passed as if assigned: a real actual rounds into an integral formal, and an
// integral formal copied out to a real actual keeps its value, not its bit pattern.
module t;
  class C;
    function int m(int x); return x; endfunction
    real fld;
    task ct(input int x, output int o); o = x + 1; endtask
  endclass

  function automatic int f(int x); return x; endfunction
  function automatic byte fb(byte x); return x; endfunction
  function automatic logic signed [99:0] fw(logic signed [99:0] x); return x; endfunction
  function automatic void fo(input int x, output int o, inout int io); o = x; io = io + 1; endfunction
  task tk(input int x, output int o, inout int io); o = x; io = io + 1; endtask
  function automatic int fe(input int x, output int o, output real q); o = x; q = x + 0.5; return 1; endfunction
  task td(input int x, output int unsigned o); #1 o = x; endtask
  task tw(output logic signed [79:0] o); o = -80'sd5; endtask

  int n;
  real r, ro, rio;
  shortreal sr, so;
  C c;

  initial begin
    // Runtime values, so that constant folding cannot answer for the call.
    r = 9.5; sr = 2.25;
    if (f(r) != 10 || f(-r) != -10 || f(sr) != 2 || f(7.0) != 7) $stop;
    r = 300.0;
    if (fb(r) != 44) $stop;
    r = -3.0;
    if (fw(r) != -3) $stop;
    r = 7.6;
    tk(r, n, n);
    rio = 4.4;
    tk(r, ro, rio);
    if (ro != 8.0 || rio != 5.0) $stop;
    rio = -4.4; r = -1.5;
    fo(r, ro, rio);
    if (ro != -2.0 || rio != -3.0) $stop;
    r = 3.5;
    td(r, ro);
    if (ro != 4.0) $stop;
    tw(ro);
    if (ro != -5.0) $stop;
    r = 2.6;
    if (fe(r, ro, n) != 1 || ro != 3.0 || n != 4) $stop;
    if (fe(r, so, so) != 1 || so != 3.5) $stop;
    c = new;
    r = 5.5;
    if (c.m(r) != 6) $stop;
    c.ct(r, so);
    if (so != 7.0) $stop;
    c.ct(r, c.fld);
    if (c.fld != 7.0) $stop;
    fo(r, c.fld, n);
    if (c.fld != 6.0) $stop;
    tk(r, c.fld, n);
    if (c.fld != 6.0) $stop;
    $write("REALARGS_OK\n");
    $finish;
  end
endmodule
