// More processes on one clock, and more names, than the generator puts into one function
module top;
  logic clk = 0;
  logic [31:0] n = 1;
  int unsigned sum = 0, want = 0, hits = 0, runs = 0;
  for (genvar j = 0; j < 2; ++j) begin : half
    wire [31:0] q [0:2599];
    for (genvar i = 0; i < 2600; ++i) begin : one_process
      logic [31:0] value = 0;
      always @(posedge clk)
        if (n[4:0] != 5'(i)) begin
          value <= value + n + i;
          hits = hits + 1;
        end
      assign q[i] = value;
    end
  end
  initial begin
    repeat (4) begin
      #1 clk = 1;
      for (int i = 0; i < 2600; ++i) if (n[4:0] != 5'(i)) begin
        want += 2 * (n + i);
        runs += 2;
      end
      #1 clk = 0;
      n = n * 3;
    end
    foreach (half[0].q[i]) sum += half[0].q[i] + half[1].q[i];
    if (sum == want && hits == runs) $write("MANYPROCESSES_OK");
    else $write("%0d %0d %0d %0d", sum, want, hits, runs);
    $finish;
  end
endmodule
