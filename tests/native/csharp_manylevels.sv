// Hundreds of clocks and resets whose first levels are read in several functions. No edge may be seen or lost at time 0.
module top;
  localparam int N = 600;
  logic [N-1:0] clks, seen = 0, fell = 0;
  int unsigned sum = 0;
  for (genvar i = 0; i < N; ++i) begin : g
    logic c = i % 3 == 0;
    assign clks[i] = c;
    initial if (i % 7 == 0) begin
      #(i % 5 + 1) c = ~c;
      #3 c = ~c;
    end
    always @(posedge c) seen[i] <= 1;
    always @(negedge c) fell[i] <= 1;
  end
  initial begin
    #1 $display("%0d %0d", $countones(seen), $countones(fell));
    #19;
    for (int i = 0; i < N; ++i) if (seen[i] != fell[i] || seen[i] != (i % 7 == 0)) sum++;
    $display("MANYLEVELS %0d %0d %0d", sum, $countones(seen), $countones(clks));
    $finish;
  end
endmodule
