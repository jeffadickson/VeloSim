// Loops with constant bounds over arrays, in every form the generator writes as a plain C++ loop, and next to
// each a form it must leave alone. The checksum is what every simulator must get.
module dut(input logic clk, rst, input logic [31:0] x, output logic [31:0] out);
  logic signed [15:0] line [3:66];             // Low bound that isn't zero
  logic signed [15:0] weight [0:63];
  logic signed [39:0] total;
  logic [6:0] narrow;
  logic signed [31:0] grid [0:3][0:15];
  logic [7:0] below [-4:11];                   // Negative low bound
  logic [15:0] pieces [15:0];                  // Descending range
  logic [31:0] table_ [0:255];                 // Copied in part: larger than four cache lines
  logic [17:0] chain [0:4];                    // Element 0 is a wire, the others are registers
  logic [31:0] seeded [0:7], copied [0:7];
  logic [7:0] halves [0:31];
  logic [11:0] sparse [0:1023];
  logic [7:0] bounded [0:7];
  logic [31:0] mix;
  logic signed [31:0] edges;

  initial begin
    for (int i = 0; i < 64; i++) weight[i] = 16'(i * 773 - 20000);
    for (int i = 0; i < 8; i++) seeded[i] = 32'hdead0000 + i;
  end

  always_comb begin
    total = 40'sd5;
    for (int i = 0; i < 64; i++) total += 40'(line[i + 3]) * 40'(weight[i]);
    narrow = 7'd3;
    for (int i = 15; i >= 0; i--) narrow = narrow + below[i - 4];
    edges = -1;
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 16; c += 3) edges = edges + grid[r][c] * (r - c);
  end

  always_ff @(posedge clk) begin
    if (rst) for (int i = 3; i <= 66; i++) line[i] <= '0;
    else begin
      line[3] <= x[15:0];
      for (int i = 4; i < 67; i++) line[i] <= line[i-1];
    end
  end
  always_ff @(posedge clk)
    if (rst) begin
      for (int r = 0; r < 4; r++) for (int c = 0; c < 16; c++) grid[r][c] <= r * 100 - c;
    end else begin
      for (int r = 0; r < 4; r++) for (int c = 0; c < 15; c++) grid[r][c] <= grid[r][c+1] + 32'(c);
      for (int r = 0; r < 4; r++) grid[r][15] <= grid[3-r][0] ^ x;
      grid[x[1:0]][x[5:2]] <= 32'(x[9:6]);     // The last store to an element wins
    end
  always_ff @(posedge clk)
    for (int i = -4; i < 12; i++)
      if (rst) below[i] <= 8'(i);
      else if (i > -4) below[i] <= below[i-1] + x[7:0];
      else below[i] <= x[15:8];
  always_ff @(posedge clk) begin
    for (int i = 0; i < 16; i++) begin
      if (rst) pieces[i] <= 16'(i);
      else if (x[i]) pieces[i][11:4] <= pieces[15-i][7:0];
      if (!rst && x[i+16]) pieces[i][i] <= 1'b1;
    end
  end
  always_ff @(posedge clk) begin
    if (rst) for (int i = 0; i < 256; i++) table_[i] <= 32'(i * i);
    else begin
      for (int i = 200; i < 240; i++) table_[i] <= table_[i] + table_[i-200];
      table_[x[7:0]] <= x;
    end
  end
  assign chain[0] = x[17:0];
  for (genvar g = 1; g < 5; g++) begin : stage
    always_ff @(posedge clk) chain[g] <= rst ? '0 : chain[g-1] + 18'(g);
  end
  // Keeps its initial values until the first store.
  always_ff @(posedge clk) begin
    copied <= seeded;
    if (!rst) seeded[x[2:0]] <= seeded[x[5:3]] + 1;
  end
  // Two processes share one array.
  always_ff @(posedge clk) for (int i = 0; i < 16; i++) halves[i] <= rst ? 8'd1 : halves[31-i] ^ x[7:0];
  always_ff @(posedge clk) for (int i = 16; i < 32; i++) halves[i] <= rst ? 8'd2 : halves[i-16] + 8'(i);
  always_ff @(posedge clk)
    if (rst) for (int i = 0; i < 1024; i++) sparse[i] <= 12'(i);
    else begin                                 // Two stores to places that move: stays a queue
      sparse[x[9:0]] <= sparse[x[19:10]] + 12'd1;
      sparse[x[15:6]] <= x[11:0];
    end

  // The stores beyond either end change nothing.
  always_ff @(posedge clk) for (int i = -2; i < 10; i++) bounded[i] <= 8'(i + 1);
  always_ff @(negedge clk)
    if (!rst) for (int i = 0; i < 8; i++) if (bounded[i] != 8'(i + 1)) $display("BOUNDS %0d %0d", i, bounded[i]);

  int first;
  always_comb begin
    mix = total[31:0] ^ {24'b0, total[39:32]} ^ {25'b0, narrow} ^ edges;
    for (int i = 0; i < 16; i++) mix = {mix[30:0], mix[31]} ^ 32'(pieces[i]) ^ 32'(below[i-4]);
    for (int i = 0; i < 256; i++) mix = {mix[28:0], mix[31:29]} ^ table_[i];
    for (int i = 0; i < 5; i++) mix += 32'(chain[i]);
    for (int i = 7; i > 0; i = i - 2) mix ^= copied[i] - copied[i-1];
    for (int i = 0; i < 32; i++) mix = mix + 32'(halves[i]) * 32'(i);
    mix ^= 32'(sparse[x[9:0]]);
    first = 32;                                // Left early
    for (int i = 0; i < 32; i++) if (x[i]) begin first = i; break; end
  end
  assign out = mix + first;
endmodule
module t;
  logic clk = 0, rst = 1;
  logic [31:0] x = 32'h1234567, out, sum = 0;
  int cycle = 0;
  always #5 clk = ~clk;
  dut d(.clk, .rst, .x, .out);
  always @(negedge clk) begin
    cycle = cycle + 1;
    rst = cycle < 3 || cycle == 150;
    if (cycle % 5 != 0) x = {x[30:0], x[31] ^ x[21] ^ x[1] ^ x[0]};
    if (cycle > 1) sum = {sum[30:0], sum[31]} ^ out;
    if (cycle == 400) begin
      $display("LOOPS %h", sum);
      $finish;
    end
  end
endmodule
