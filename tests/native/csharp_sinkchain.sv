// A register whose input comes from 300 wires in a row, each of them read twice. All of the logic moves into the
// process of the register, more blocks than compilers allow to nest.
module tb;
  localparam int N = 300;
  logic clk = 0, rst = 1;
  logic [31:0] seed = 32'h1234567, sum = 0, last = 0;
  logic signed [15:0] small_sum = 0;

  for (genvar i = 0; i < N; ++i) begin : step
    logic [31:0] now;
    logic signed [15:0] narrow;
    if (i == 0) begin : first
      assign now = seed + 1;
      always_comb narrow = 16'(seed);
    end else begin : next
      assign now = {step[i-1].now[30:0], step[i-1].now[31]} ^ (step[i-1].now >> 3) ^ 32'(i);
      always_comb begin
        narrow = step[i-1].narrow + 16'sd3;
        if (step[i-1].narrow[2]) narrow = -step[i-1].narrow;
      end
    end
  end

  always_ff @(posedge clk) sum <= sum + (step[N-1].now ^ (step[N-1].now << 5));
  always_ff @(posedge clk or posedge rst)
    if (rst) small_sum <= 7;
    else small_sum <= small_sum + (step[N-1].narrow ^ (step[N-1].narrow >>> 1));

  initial begin
    for (int c = 0; c < 50; ++c) begin
      #5 clk = 1;
      #5 clk = 0;
      if (c == 2) rst = 0;
      if (c % 4 == 0) seed = seed * 32'd1103515245 + 32'd12345;
      last = sum;
    end
    $display("SINK_CHAIN %h %h", last, small_sum);
    $finish;
  end
endmodule
