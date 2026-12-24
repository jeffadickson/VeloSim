// Forms of bins, crosses and generate blocks (IEEE 1800-2023 clause 19), with percentages worked out by hand.
module t;
  int errors;
  bit [3:0] a, b; bit [1:0] c, d; bit signed [3:0] s; bit [7:0] v; bit go;
  int list[] = '{2, 4, 6};
  task check(string what, real got, real want);
    if (got - want > 0.001 || want - got > 0.001) begin $display("%s got %0f, expected %0f", what, got, want); errors++; end
  endtask

  // Repetitions
  covergroup g_rep;
    r1: coverpoint a { bins x = (3 [*3]); }
    r2: coverpoint a { bins x = (3 [*2:3] => 5); }
    r3: coverpoint a { bins x = (1 => 3 [->2] => 5); }
    r4: coverpoint a { bins x = (1 => 3 [=2] => 5); }
    r5: coverpoint a { bins x[] = (1, 2 => [3:4]); }        // 4 bins
    r6: coverpoint a { wildcard bins x = (4'b00?1 => 4'b1??0); }
    r7: coverpoint a { bins x = (1 => 3); bins o = default sequence; }
  endgroup
  task play(g_rep g, int n, bit [31:0] text); for (int i = n - 1; i >= 0; i--) begin a = text[i*4 +: 4]; g.sample(); end endtask

  // Wildcard arrays and filters, bins from a set, tolerance ranges, bins by filter alone
  covergroup g_bins;
    w1: coverpoint a { wildcard bins x[] = {4'b1?0?}; }                // 8 9 12 13
    w2: coverpoint a { wildcard bins x[] = {4'b1?0?} with (item != 9); } // 8 12 13
    e1: coverpoint a { bins x[] = list; }                               // 2 4 6
    t1: coverpoint a { bins x[] = {[8 +/- 1]}; }                        // 7 8 9
    t2: coverpoint v { bins x[] = {[100 +%- 2]}; }                      // 98..102
    f1: coverpoint a { bins x[] = f1 with (item % 5 == 0); }            // 0 5 10 15
    s1: coverpoint s { wildcard bins neg = {4'b1???}; bins pos = {[0:7]}; }
    w3: coverpoint v { wildcard bins x = {4'b1??0}; }                   // upper bits are 0
  endgroup

  // Cross of variables: implicit coverpoints of 4 bins each, cross of 16
  covergroup g_var; x: cross c, d; endgroup

  // Bins of a cross
  covergroup g_cross;
    pc: coverpoint c; // 4
    pd: coverpoint d { bins lo = {0, 1}; bins hi[] = {2, 3}; } // 3
    x1: cross pc, pd { bins u = binsof(pc) intersect {[0:1]}; }                      // u + 6 auto = 7
    x2: cross pc, pd { ignore_bins i = binsof(pd.lo) || binsof(pc) intersect {3}; }   // 2 pd * 3 pc = 6
    x3: cross pc, pd { bins m = ! binsof(pd.lo) && binsof(pc); option.cross_retain_auto_bins = 0; } // 1
    x4: cross pc, pd { bins e = x4 with (pc == pd); option.cross_retain_auto_bins = 0; bins z = x4 with (pc + pd == 1) matches 2; }  // e; z needs two value pairs in one bin: none
    x5: cross pc, pd { bins off = binsof(pc) iff (go); option.cross_retain_auto_bins = 0; } // 1
  endgroup

  // In generate blocks
  for (genvar i = 0; i < 2; i++) begin : gen
    covergroup g; p: coverpoint a { bins x = {i}; bins y = {i + 4}; } endgroup
    g k = new;
  end
  if (1) begin : only
    covergroup g @(posedge go); p: coverpoint a { bins x = {5}; } endgroup
    g k = new;
  end else begin : never
    covergroup g; p: coverpoint a; endgroup
  end

  g_rep r; g_bins n; g_var y = new; g_cross x = new;
  initial begin
    r = new; play(r, 3, 'h333);  check("rep3", r.r1.get_inst_coverage(), 100);
    r = new; play(r, 4, 'h3353); check("rep3 broken", r.r1.get_inst_coverage(), 0); check("rep2:3", r.r2.get_inst_coverage(), 100);
    r = new; play(r, 4, 'h1350); check("one of 2:3", r.r2.get_inst_coverage(), 0);
    r = new; play(r, 6, 'h103035); check("goto", r.r3.get_inst_coverage(), 100); check("nonconsecutive", r.r4.get_inst_coverage(), 100);
    r = new; play(r, 7, 'h1030305); check("goto needs 5 at once", r.r3.get_inst_coverage(), 0); check("nonconsecutive waits", r.r4.get_inst_coverage(), 100);
    r = new; play(r, 7, 'h1030335); check("goto counts only two", r.r3.get_inst_coverage(), 0); check("equals counts only two", r.r4.get_inst_coverage(), 0);
    r = new; play(r, 4, 'h1324); check("transition array", r.r5.get_inst_coverage(), 50);
    r = new; play(r, 2, 'h3e); check("wildcard steps", r.r6.get_inst_coverage(), 100); check("default sequence", r.r7.get_inst_coverage(), 0);

    n = new; a = 8; v = 100; s = -3; n.sample(); a = 9; v = 5; n.sample(); a = 4; v = 8'b1110; n.sample();
    check("wildcard array", n.w1.get_inst_coverage(), 50); check("wildcard filter", n.w2.get_inst_coverage(), 100.0 / 3);
    check("set", n.e1.get_inst_coverage(), 100.0 / 3); check("tolerance", n.t1.get_inst_coverage(), 200.0 / 3); check("percent", n.t2.get_inst_coverage(), 20);
    check("filter alone", n.f1.get_inst_coverage(), 0); check("signed wildcard", n.s1.get_inst_coverage(), 50); check("wildcard zero above", n.w3.get_inst_coverage(), 100);
    n = new; v = 8'b11110; n.sample(); check("wildcard upper bits", n.w3.get_inst_coverage(), 0);

    c = 1; d = 2; y.sample(); check("implicit cross", y.x.get_inst_coverage(), 100.0 / 16); check("implicit group", y.get_inst_coverage(), (25 + 25 + 6.25) / 3);

    c = 0; d = 0; x.sample();
    check("x1 u", x.x1.get_inst_coverage(), 100.0 / 7); check("x2 ignored", x.x2.get_inst_coverage(), 0); check("x3 0", x.x3.get_inst_coverage(), 0);
    check("x4 e", x.x4.get_inst_coverage(), 100); check("x5 iff", x.x5.get_inst_coverage(), 0);
    c = 2; d = 3; go = 1; x.sample();
    check("x1 auto", x.x1.get_inst_coverage(), 200.0 / 7); check("x2 auto", x.x2.get_inst_coverage(), 100.0 / 6); check("x3 1", x.x3.get_inst_coverage(), 100);
    check("x5 on", x.x5.get_inst_coverage(), 100);

    a = 5; gen[0].k.sample(); gen[1].k.sample(); check("gen 0", gen[0].k.get_inst_coverage(), 0); check("gen 1", gen[1].k.get_inst_coverage(), 50);
    go = 0; #1 go = 1; #1 check("only", only.k.get_inst_coverage(), 100);
    if (errors == 0) $display("COVERGROUP_FORMS_OK");
    $finish;
  end
endmodule
