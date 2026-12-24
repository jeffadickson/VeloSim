// Compiled without timing support. A mailbox that never waits still works.
module t;
  mailbox #(int) m;
  semaphore s;
  int v;
  initial begin
    m = new(1);
    s = new(1);
    if (m.num() != 0 || !m.try_put(4) || m.try_put(5) || m.num() != 1) $stop;
    if (!m.try_get(v) || v != 4 || m.try_get(v)) $stop;
    if (!s.try_get() || s.try_get()) $stop;
    $display("UNTIMED_MAILBOX_OK");
    $finish;
  end
endmodule
