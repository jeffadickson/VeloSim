// Initial blocks that never wait: returns, disables, text that looks like generated code, a wait between them, and an early end
module child #(parameter int ID = 0) (input logic clk, output int count);
  int order;
  initial begin
    order = top.next_order();
    count = ID;
  end
  always @(posedge clk) count <= count + 1;
endmodule

module top;
  logic clk = 0;
  int calls = 0;
  int counts [8];
  int found = -1;
  int late = 0;
  process self;
  always #5 clk = ~clk;

  function automatic int next_order();
    calls = calls + 1;
    return calls;
  endfunction

  function automatic void stop(input int code);
    if (code == 3) begin
      $display("PLAIN_OK %0d %0d", calls, late);
      $finish;
    end
  endfunction

  for (genvar i = 0; i < 8; ++i) begin : g
    child #(i * 10) c (.clk, .count(counts[i]));
  end

  initial $display("co_return; co_await 'x' \"co_return;\"");
  initial begin : search
    for (int i = 0; i < 8; ++i)
      if (i == 5) begin
        found = i;
        disable search;
      end
    found = 99;
  end
  initial begin
    self = process::self();
    if (self == null) $display("no process");
  end
  initial begin
    if (self != null && self.status() != process::FINISHED) $display("not finished");
  end
  initial fork
    late = late + 1;
    late = late + 1;
  join
  initial begin
    #17;
    if (found != 5) $display("found %0d", found);
    foreach (counts[i]) if (counts[i] != i * 10 + 2) $display("count %0d is %0d", i, counts[i]);
    stop(3);
    $display("after the end");
  end
endmodule
