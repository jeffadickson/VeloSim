// A blocking write must keep updates already scheduled for the same variable.
module t;
  bit clk;
  bit [7:0] whole, parts;
  bit [99:0] wide;
  bit [1:0][2:0] lanes;
  bit [95:0] row;
  real level;
  int cycles;
  always #5 clk = ~clk;
  // One process schedules bits that another one assigns around.
  always @(posedge clk) begin
    cycles <= cycles + 1;
    wide[3:0] <= 4'h7;
    row[90:20] <= '1;
    level <= 1.5;
  end
  always @(posedge clk) begin
    wide[99:96] = 4'hf;
    row[19:0] = 20'h1;
    level = 0.5;
  end
  for (genvar i = 0; i < 2; i++) always begin
    lanes[i] <= 3;
    if (lanes[i] != 0) $fatal(1, "lane %0d not cleared", i);
    @(posedge clk);
    if (lanes[i] != 3) $fatal(1, "lane %0d lost its update", i);
    lanes[i] = 2;
    #1 lanes[i] = 0;
  end
  initial begin
    whole <= 8'h11;
    whole = 8'h22;
    parts[3:0] <= 4'h7;
    parts[7:4] = 4'h9;
    if (whole != 8'h22 || parts != 8'h90) $fatal(1, "scheduled too early");
    #1;
    if (whole != 8'h11 || parts != 8'h97) $fatal(1, "same process %h %h", whole, parts);
    #35;
    if (cycles != 4 || wide != {4'hf, 92'h0, 4'h7}[99:0] || level != 1.5) $fatal(1, "two processes %h %f", wide, level);
    if (row != {5'h0, {71{1'b1}}, 20'h1}) $fatal(1, "wide part %h", row);
    $display("MIXED_WRITES_OK");
    $finish;
  end
endmodule
