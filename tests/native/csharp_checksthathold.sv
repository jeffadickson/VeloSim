// Assertions that can't fail in two-state simulation, such as those that look for x bits, are left out together with
// the logic that only they read. The others still see everything they read, also what nothing else does, through ports.
module leaf(input logic clock, input logic [7:0] data, input logic ok);
  logic [7:0] only_here, only_x;
  assign only_here = data ^ 8'h5a;
  assign only_x = data * 8'd3;
  x0: assert property (@(posedge clock) (^only_x) !== 1'bx) else $fatal(1, "x");
  x1: assert property (@(posedge clock) disable iff (!ok) !$isunknown(only_x)) else $fatal(1, "x");
  x2: assert property (@(posedge clock) ok |-> (only_x !== 8'hx && !$isunknown(data))) else $fatal(1, "x");
  x3: assert property (@(posedge clock) $isunknown(ok) |-> only_x == 0) else $fatal(1, "x");
  x4: assume property (@(posedge clock) not (only_x === 8'bx)) else $fatal(1, "x");
  always_comb x5: assert (ok !== 1'bx) else $fatal(1, "x");
  real_check: assert property (@(posedge clock) only_here != 8'h5f) else $display("data is 5 at %0t", $time);
  delayed: assert property (@(posedge clock) disable iff (!ok) only_here[0] |=> !only_here[0]) else $display("twice at %0t", $time);
endmodule

module middle(input logic clock, input logic [7:0] data);
  logic enable, seldom;
  assign enable = data > 3;
  assign seldom = data[2:0] == 5;
  gated g(.clock(clock), .on(seldom), .data(data));
  leaf l(.clock(clock), .data(data), .ok(enable));
endmodule

module gated(input logic clock, input logic on, input logic [7:0] data);
  some: assert property (@(posedge clock iff on) data != 13) else $display("data is 13 at %0t", $time);
endmodule

// Assertions on a clock that a register makes see the values from before that clock's own registers change.
module divided(input logic clock);
  logic half = 0, quarter = 0;
  logic [3:0] a = 0, b = 0, c = 0;
  int seen = 0;
  always_ff @(posedge clock) half <= ~half;
  always_ff @(posedge half) begin
    quarter <= ~quarter;
    a <= a + 1;
    b <= a;
  end
  always_ff @(posedge quarter) c <= c + 1;
  same: assert property (@(posedge half) b + 4'd1 == a || a == 0) else $display("half: %0d %0d at %0t", a, b, $time);
  two: assert property (@(posedge half) disable iff (c == 1) a[1:0] == 1 |=> a[1:0] != 2) else seen <= seen + 1;
  slow: assert property (@(posedge quarter) c != 2) else $display("c is 2 at %0t, seen %0d", $time, seen);
  fall: assert property (@(negedge quarter) c < 3) else $display("c is %0d at %0t, seen %0d", c, $time, seen);
endmodule

module t;
  logic clk = 0;
  logic [7:0] count = 0;
  initial begin repeat (3) @(posedge clk); #2 $display("three"); end
  int calls = 0, passes = 0, bad = 0;
  always #5 clk = ~clk;
  always_ff @(posedge clk) count <= count + (count[1:0] == 1 ? 8'd2 : 8'd1);
  divided d(.clock(clk));
  middle m(.clock(clk), .data(count));

  function automatic logic called();
    calls++;
    return 1;
  endfunction
  // Nothing reads what this process writes, but it holds an assertion, whose action schedules an update.
  int nobody = 0;
  logic marked = 0;
  always @(negedge clk) begin
    within_process: assert property (disable iff (count < 2) count != 9) else marked <= 1;
    nobody <= nobody + 1;
  end
  always_ff @(posedge clk) marked <= 0;
  always_ff @(posedge clk) if (marked) $display("marked at %0t", $time);

  // The call counts, so this one stays. So do those with something to do on a pass, and those that ask for x bits.
  always @(posedge clk) begin
    assert (called() !== 1'bx) else $display("wrong");
    assert (count === 8'hx) else bad++;
    keeps: assert property (count !== 8'hx) passes++;
  end
  always @(negedge clk) if ($time > 300) begin
    $display("count %0d calls %0d passes %0d bad %0d", count, calls, passes, bad);
    $finish;
  end
endmodule
