// Bins of a cross in a class: precedence, negation, filters and implicit coverpoints (IEEE 1800-2023 19.6).
module t;
  int errors;
  task check(string what, real got, real want);
    if (got - want > 0.001 || want - got > 0.001) begin $display("%s got %0f, expected %0f", what, got, want); errors++; end
  endtask
  class k #(int N = 2);
    bit [1:0] c, d;
    covergroup cg(int top) with function sample(bit on);
      pc: coverpoint c { bins v[] = {[0:3]}; }
      pd: coverpoint d { bins v[] = {[0:3]}; }
      // && binds more tightly than ||
      x1: cross pc, pd { bins u = binsof(pc) intersect {0} || binsof(pc) intersect {1} && binsof(pd) intersect {[0:top]}; }
      x2: cross pc, pd { ignore_bins i = !(binsof(pc) intersect {0} && binsof(pd) intersect {0}); }
      x3: cross pc, pd { illegal_bins bad = x3 with (pc + pd > N) iff (on); }
      x4: cross c, pd { bins one = binsof(c) intersect {N}; }
      tr: coverpoint c { bins up[] = (0 => 1), (1 => 2 [*2]); }
      xt: cross tr, pd;
    endgroup
    function new(); cg = new(1); endfunction
    function real all(); return cg::tr::get_coverage(); endfunction
  endclass
  k #(3) o;
  initial begin
    o = new; o.c = 0; o.d = 0; o.cg.sample(1);
    check("x1", o.cg.x1.get_inst_coverage(), 100.0 / 11); // 4 + 2 combinations in u, 10 left
    check("x2", o.cg.x2.get_inst_coverage(), 100);
    check("x3", o.cg.x3.get_inst_coverage(), 10);         // 6 of 16 sums are above 3
    check("x4", o.cg.x4.get_inst_coverage(), 100.0 / 13);
    o.c = 1; o.d = 3; o.cg.sample(0);
    check("x1 b", o.cg.x1.get_inst_coverage(), 200.0 / 11);
    check("x3 off", o.cg.x3.get_inst_coverage(), 10);
    check("tr", o.cg.tr.get_inst_coverage(), 50);
    check("xt", o.cg.xt.get_inst_coverage(), 12.5);
    check("type of an item", o.all(), 50); check("type from outside", k#(3)::cg::get_coverage(), o.cg.get_inst_coverage());
    if (errors == 0) $display("CROSS_BINS_OK");
    $finish;
  end
endmodule
