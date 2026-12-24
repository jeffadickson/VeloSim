// A combinational block with a task, an event trigger or a disable runs once for each
// change of its inputs, and it can force a variable.
module t;
  logic [3:0] in = 1, twice, seen; logic held, copy; int woken; event e;
  task show(input logic [3:0] v); $display("show %0d", v); endtask
  always_comb begin
    twice = in * 2;
    show(twice);
    ->e;
  end
  always @(e) woken++;
  // Ends the wait of the initial block below, and leaves its own endless loop.
  always_comb begin : looping
    if (in == 5) disable waiting;
    seen = 0;
    forever begin
      seen = seen + 1;
      if (seen == in) disable looping;
    end
  end
  always_comb begin
    copy = held;
    force held = in[0];
    release held;
  end
  initial begin : waiting
    #100 $stop;
  end
  initial begin
    #1 if (twice != 2 || seen != 1 || copy !== 1) $stop;
    in = 5; #1 if (twice != 10 || seen != 5) $stop;
    in = 6; #1 if (twice != 12 || seen != 6 || copy !== 0) $stop;
    if (woken != 3) begin $display("woken %0d", woken); $stop; end
    #200 $display("COMBEFFECTS_OK"); $finish;
  end
endmodule
