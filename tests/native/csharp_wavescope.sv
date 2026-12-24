// A dump of one instance holds that instance alone, under the names the
// source gives it. Array elements and reals are recorded with their type,
// and --trace-coverage adds the counters.
module leaf(input logic [3:0] x);
  logic [7:0] word;
  logic [3:0] rows[1:0];
  real level;
  if (1) begin : g
    logic inner = 1'b1;
  end
  begin
    logic bare = 1'b1;
  end
  initial begin
    static int count = 3;
    word = 8'h5a;
    rows[0] = x;
    rows[1] = 4'h9;
    level = 1.5;
    seen : cover (x == 6);
  end
endmodule

module t;
  logic outside = 1'b1;
  leaf u(.x(4'h6));
  leaf v(.x(4'h7));
  initial begin
    $dumpfile("wavescope.vcd");
    $dumpvars(0, u);
    #1;
    // A backslash pair is one character, decoded once.
    $display("a\\nb");
    $finish;
  end
endmodule
