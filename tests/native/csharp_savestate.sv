// The optimized model writes its registers, memory elements and stored wires at one time (--save-state).
typedef struct packed { logic [3:0] tag; logic valid; } entry_t;

module counter #(parameter int W = 4) (input logic clk, output logic [W-1:0] value);
  initial value = '0;
  always_ff @(posedge clk) value <= value + 1'b1;
endmodule

module Case;
  // Arrays of functions and blocks aren't part of the state.
  function automatic logic first();
    logic unused [2];
    unused = '{default: 1'b1};
    return unused[0];
  endfunction
  logic clk = 0;
  logic [99:0] wide [0:2];
  logic [7:0] down [3:2];
  entry_t entry;
  real level = 0.5;
  int unsigned n = 0;
  logic [3:0] small_count;
  logic [69:0] long_count;
  counter small_one (.clk, .value(small_count));
  counter #(70) long_one (.clk, .value(long_count));
  always #5 clk = ~clk;
  initial begin
    foreach (wide[i]) wide[i] = '0;
    foreach (down[i]) down[i] = 8'(i);
    entry = '0;
    entry.valid = first();
    begin
      logic unused [1];
      unused = '{default: 1'b0};
    end
  end
  // Both writes must reach the element.
  always_ff @(posedge clk) begin
    n <= n + 1;
    wide[1][2] <= 1'b1;
    wide[1][99] <= 1'b1;
    down[3] <= 8'h5a;
    entry <= '{tag: 4'(n), valid: 1'b1};
    level <= level + 1.0;
  end
  initial begin
    #500 $display("%0d %0d %h %h %h %f", small_count, long_count, wide[1], down[3], entry, level);
    $finish;
  end
endmodule
