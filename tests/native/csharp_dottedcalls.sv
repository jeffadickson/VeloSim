// Calls through instance paths: down from the top's own name, into an instance
// array, and up by module name.
module leaf #(parameter int P = 0) ();
  int g = P * 10;
  function int get(input bit x); return g + int'(x); endfunction
  task check(input int want); if (want != P) $stop; endtask
  function int up(); return mid.name(1); endfunction
endmodule

module mid #(parameter int BASE = 0) ();
  leaf #(BASE + 1) c0();
  leaf #(BASE + 2) c1();
  function int name(input bit x); return 70 + BASE + int'(x); endfunction
  initial #1 if (mid.name(0) != 70 + BASE || mid.c1.get(0) != (BASE + 2) * 10) $stop;
endmodule

module cell_array;
  int hits = 0;
  function void hit(int n); hits += n; endfunction
endmodule

module t;
  mid #(0) m0();
  mid #(4) m1();
  cell_array u[0:1]();
  initial t.u[1].hit(5);
  initial begin
    #2;
    if (m0.c0.get(1) != 11 || m1.c1.get(0) != 60 || t.m1.c0.get(0) != 50) $stop;
    if (m0.c1.up() != 71 || m1.c0.up() != 75) $stop;
    m1.c1.check(6);
    t.m0.c0.check(1);
    if (u[1].hits != 5 || u[0].hits != 0) $stop;
    $display("DOTTED_CALLS_OK");
    $finish;
  end
endmodule
