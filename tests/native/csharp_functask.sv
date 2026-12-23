// A function that calls a task which waits. The task runs to its first wait
// and finishes on its own; the function returns at once.
module t;
  bit clk = 0;
  int log = 0;
  always #5 clk = ~clk;
  class Writer;
    int total = 0;
    task write(int k);
      total += k;
      @(posedge clk);
      log = log * 10 + k;
    endtask
  endclass
  class Port;
    Writer w = new;
    function void put(int k); w.write(k); endfunction
  endclass
  initial begin
    automatic Port p = new;
    p.put(1);
    p.put(2);
    if (p.w.total != 3 || log != 0) $stop;
    #6 if (log != 12) $stop;
    $display("FUNC_TASK_OK");
    $finish;
  end
endmodule
