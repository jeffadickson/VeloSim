// The event of a clocking block wakes its waiters after nonblocking updates (14.13).
// Also covers instance paths in %p and %m.
interface bus;
  logic clk = 0, d = 0;
  clocking cb @(posedge clk); input #1 d; endclocking
  always #5 clk = ~clk;
  always @(posedge clk) d <= 1;
  function void who(); $display("%m"); endfunction
endinterface
module t;
  class Holder; virtual bus v; virtual bus w[2]; endclass
  bus b0();
  virtual bus vb = b0;
  Holder h;
  initial begin
    @(vb.cb);
    if (!b0.d) $stop;
    b0.d = 0;
    @(b0.cb);
    if ($time != 15 || b0.cb.d) $stop;
    h = new; h.v = b0; h.w[1] = b0;
    $display("%p", h);
    begin : inner
      b0.who();
    end
    $display("OBSERVEDCLOCK_OK");
    $finish;
  end
endmodule
