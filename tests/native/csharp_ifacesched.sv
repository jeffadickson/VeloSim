// Tasks reached through interface handles must wake ordinary processes.
class Message;
  string where;
  function void set_context(string name); where = name; endfunction
endclass
interface Link (output logic a, output logic b);
  Message m;
  event e;
  int events = 0;
  task go(); helper(); helper(); endtask
  task helper(); m.set_context("helper"); ->e; a <= 1; endtask
  always @(e) events++;
endinterface
class Driver;
  virtual Link vif;
  function new(virtual Link vif); this.vif = vif; endfunction
  task go(); vif.go(); endtask
endclass

interface Clocked;
  logic clk = 0, active = 0;
  realtime period = 0;
  always @* if (active && period == 0.0) begin
    automatic process p = process::self();
    if (p == null) $stop;
  end
  function void set_period(realtime p); period = p; endfunction
  function void start(); if (period) active = 1; endfunction
endinterface
class Starter;
  virtual Clocked vif;
  task run(); vif.set_period(5); #10; vif.start(); endtask
endclass

// A clocking block reached only through a modport port.
interface Sampled (input logic clk);
  logic last;
  clocking cb @(posedge clk); inout last; endclocking
  modport both(clocking cb, inout last);
  modport only(clocking cb);
endinterface
module writer (Sampled.only port);
  initial begin @(port.cb); port.cb.last <= 1; end
endmodule
module mixed (Sampled.both port);
  initial begin @(port.cb); port.cb.last <= 1; end
endmodule

module t;
  wire a, b;
  bit clk;
  virtual Link vif;
  Link link (a, b);
  Clocked clocked ();
  Sampled s1 (clk), s2 (clk);
  writer w1 (s1);
  mixed w2 (s2);
  int woken = 0;
  always #5 clk = ~clk;
  initial begin
    Driver d;
    automatic Starter s = new;
    s1.last = 0;
    s2.last = 0;
    vif = t.link;
    t.link.m = new;
    d = new(t.link);
    #1 d.go();
    s.vif = clocked;
    s.run();
    #2;
    if (woken != 1 || link.m.where != "helper" || link.events < 1) $stop;
    if (!clocked.active || clocked.period != 5.0) $stop;
    if (s1.last !== 1 || s2.last !== 1) $stop;
    $display("IFACESCHED_OK");
    $finish;
  end
  always @(posedge a) vif.b <= 1;
  always @(*) if (a && b) woken = 1;
endmodule
