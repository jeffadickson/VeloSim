// A class writes `ready` of one interface with a nonblocking assignment through a virtual interface. In the other
// interface logic drives `ready`, and a commit there must keep what the logic wrote.
interface Bus;
  logic ready;
  logic [7:0] data;
endinterface

class Driver;
  virtual Bus bus;
  task set(input logic value, input logic [7:0] data);
    bus.ready <= value;
    bus.data <= data;
  endtask
endclass

module t;
  logic clk = 0;
  always #5 clk = ~clk;
  Bus source ();
  Bus sink ();
  assign sink.ready = source.ready;
  Driver to_source = new, to_sink = new;
  int errors = 0;
  initial begin
    to_source.bus = source;
    to_sink.bus = sink;
    source.ready = 0;
    source.data = 0;
    for (int i = 1; i <= 20; i++) begin
      @(posedge clk);
      to_source.set(i[0], 8'(i));
      @(negedge clk);
      to_sink.bus.data <= 8'(i + 100);   // Commits a register beside sink.ready
      #1;
      if (source.ready !== i[0] || sink.ready !== i[0]) errors++;
      if (source.data !== 8'(i) || sink.data !== 8'(i + 100)) errors++;
    end
    $display("VIF_LOGIC %0d", errors);
    $finish;
  end
endmodule
