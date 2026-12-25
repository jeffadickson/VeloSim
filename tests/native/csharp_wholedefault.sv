// Clearing a whole array of wide elements counts as a write of it, so it happens every time and not only at the start.
module t;
  logic clk = 0;
  logic [7:0] count = 0;
  logic [127:0] state [2];
  logic done, other;
  logic [99:0] digest [2];
  logic [7:0] narrow [2];
  logic [200:0] out;
  logic [99:0] stored [2], chosen [2], given [2];
  always #5 clk = !clk;
  always_ff @(posedge clk) begin
    count <= count + 1;
    state[0] <= {16{count}};
    state[1] <= {16{~count}};
  end
  always_comb begin
    done = 1'b0;
    digest = '{default: '0};
    if (count[1:0] == 2 && other) begin
      done = 1'b1;
      for (int i = 0; i < 2; i++) digest[i] = state[i][99:0];
    end
  end
  always_comb begin
    narrow = '{default: '0};
    if (count[2]) for (int i = 0; i < 2; i++) narrow[i] = state[i][7:0];
  end
  // The same default in a register, as a choice, and as a copy.
  always_ff @(posedge clk) begin
    stored <= '{default: '0};
    if (count[0]) stored[1] <= state[0][99:0];
  end
  always_comb begin
    chosen = count[3] ? digest : stored;
    if (count[1]) chosen[0] = 100'(count);
  end
  always_comb begin
    given = '{100'h5, 100'h6};
    for (int i = 0; i < 2; i++) if (count[i]) given[i] = state[i][127:28];
  end
  assign other = count[4] ^ count[3];
  assign out = {done, digest[1], digest[0]};
  always @(negedge clk) begin
    $display("%0d %b %h %h %h", count, done, out, narrow[0], narrow[1]);
    $display("  %h %h %h %h %h %h", stored[0], stored[1], chosen[0], chosen[1], given[0], given[1]);
    if (count == 40) $finish;
  end
endmodule
