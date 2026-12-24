// Covergroups inside classes (IEEE 1800-2023 19.4). The percentages are worked out by hand.
package pk;
  class packet; rand bit [1:0] kind; bit [7:0] len; endclass
  class collector;
    packet p;
    covergroup cg;
      option.per_instance = 1;
      k: coverpoint p.kind;
      l: coverpoint p.len { bins small_ = {[0:9]}; bins big = {[10:255]}; }
      kl: cross k, l;
    endgroup
    extern function new();
    function void write(packet q); p = q; cg.sample(); endfunction
  endclass
  function collector::new(); cg = new; endfunction
endpackage

class sized #(type T = int, int TOP = 3, parameter string TAG = "x");
  T value;
  local int limit;
  covergroup cov(int extra) with function sample(T v, bit on = 1);
    option.name = TAG;
    a: coverpoint v iff (on) { bins each[] = {[0:TOP + extra]}; }
    b: coverpoint value > limit;
  endgroup
  function new(int l); limit = l; cov = new(l); endfunction
  function void hit(T v); this.cov.sample(v); endfunction
endclass

class derived extends sized #(byte, 1);
  bit odd;
  covergroup mine; coverpoint odd; endgroup
  function new(); super.new(2); this.mine = new(); endfunction
endclass

class clocked;
  event tick; bit [1:0] s;
  covergroup cg @(tick); coverpoint s; endgroup
  function new(); cg = new; endfunction
endclass

module t;
  import pk::*;
  collector c; packet q; sized #(byte, 1) s1; sized s2; derived d; clocked k1, k2;
  class inner; int v; covergroup cg; coverpoint v { bins lo = {0}; bins hi = {1}; } endgroup function new(); cg = new; endfunction endclass
  inner in1;
  function automatic void near(string what, real got, real want);
    if (got < want - 0.01 || got > want + 0.01) begin $display("%s is %f, not %f", what, got, want); $stop; end
  endfunction
  initial begin
    c = new; q = new;
    q.kind = 1; q.len = 5; c.write(q);
    near("k", c.cg.k.get_inst_coverage(), 25);
    near("l", c.cg.l.get_inst_coverage(), 50);
    near("kl", c.cg.kl.get_inst_coverage(), 12.5);
    near("cg", c.cg.get_inst_coverage(), 87.5 / 3);
    q.len = 200; c.write(q); q.kind = 2; c.write(q);
    near("cg later", c.cg.get_inst_coverage(), (50 + 100 + 37.5) / 3);
    s1 = new(1); s2 = new(0);
    s1.value = 2;
    s1.hit(0); s1.hit(2); s1.cov.sample(1, 0);
    near("a", s1.cov.a.get_inst_coverage(), 200.0 / 3);
    near("b", s1.cov.b.get_inst_coverage(), 50);
    s1.value = 0; s1.hit(0);
    near("b both", s1.cov.b.get_inst_coverage(), 100);
    if (s1.cov.option.name != "x") $stop;
    s2.hit(3);
    near("s2", s2.cov.a.get_inst_coverage(), 25);
    d = new; d.hit(3); d.mine.sample(); d.odd = 1; d.mine.sample();
    near("d", d.mine.get_inst_coverage(), 100);
    near("d base", d.cov.a.get_inst_coverage(), 25);
    near("type of both", s1.cov.a.get_coverage(), (200.0 / 3 + 25) / 2);
    k1 = new; k2 = new; #1;
    k1.s = 1; -> k1.tick; #1; k1.s = 2; -> k1.tick; k2.s = 3; #1;
    near("k1", k1.cg.get_inst_coverage(), 50);
    near("k2", k2.cg.get_inst_coverage(), 0);
    in1 = new; in1.cg.sample(); near("inner", in1.cg.get_inst_coverage(), 50);
    $display("CLASS_COVERGROUPS_OK");
    $finish;
  end
endmodule
