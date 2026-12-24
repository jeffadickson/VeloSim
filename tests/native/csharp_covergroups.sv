// Covergroups outside classes count their bins (IEEE 1800-2023 clause 19). The percentages are worked out by hand.
package counts;
  covergroup values(int top) with function sample(int v);
    cp: coverpoint v { bins each[] = {[0:top]}; }
  endgroup
endpackage

module watched(input logic clk, input logic [1:0] d);
  covergroup seen @(posedge clk);
    coverpoint d;
  endgroup
  seen c = new;
endmodule

module t;
  typedef enum logic [2:0] {IDLE = 0, RUN = 3, DONE = 6} state_t;
  state_t state;
  int v;
  logic enabled = 0, hot = 0, clk = 0;
  logic [1:0] d1 = 0, d2 = 0;
  watched w1(.clk(clk), .d(d1));
  watched w2(.clk(clk), .d(d2));

  covergroup mixed;
    s: coverpoint state;
    h: coverpoint hot iff (enabled);
    r: coverpoint v { bins low = {[0:9]}; bins high = {[10:19]}; ignore_bins gone = {5}; bins other = default; }
    both: cross s, h { option.weight = 0; }
  endgroup
  mixed a = new, b = new;
  counts::values p = new(3);

  function automatic void near(string what, real got, real want);
    if (got < want - 0.01 || got > want + 0.01) begin
      $display("%s is %f, not %f", what, got, want);
      $stop;
    end
  endfunction

  initial begin
    near("nothing", a.get_inst_coverage(), 0);
    state = IDLE;
    v = 5;  // Ignored, so neither low nor other is hit.
    a.sample();
    near("one state of three", a.s.get_inst_coverage(), 100.0 / 3);
    near("not enabled", a.h.get_inst_coverage(), 0);
    near("ignored", a.r.get_inst_coverage(), 0);
    state = RUN;
    v = 12;
    enabled = 1;
    a.sample();
    near("two states", a.s.get_inst_coverage(), 200.0 / 3);
    near("cold only", a.h.get_inst_coverage(), 50);
    near("high", a.r.get_inst_coverage(), 50);
    near("one pair of six", a.both.get_inst_coverage(), 100.0 / 6);
    near("group", a.get_inst_coverage(), (200.0 / 3 + 50 + 50) / 3);
    v = 100;
    a.sample();
    near("default is not counted", a.r.get_inst_coverage(), 50);
    a.stop();
    v = 1;
    a.sample();
    near("stopped", a.r.get_inst_coverage(), 50);
    a.start();
    a.sample();
    near("started", a.r.get_inst_coverage(), 100);
    near("another instance", b.get_inst_coverage(), 0);
    p.sample(0);
    p.sample(3);
    p.sample(3);
    p.sample(7);
    near("package group", p.get_inst_coverage(), 50);
    for (int i = 0; i < 4; i++) begin
      d1 = i[1:0];
      #1 clk = 1;
      #1 clk = 0;
    end
    near("first watcher", w1.c.get_inst_coverage(), 100);
    near("second watcher", w2.c.get_inst_coverage(), 25);
    $display("COVERGROUPS_OK");
    $finish;
  end
endmodule
