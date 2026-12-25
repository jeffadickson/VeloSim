// Delayed assignments in a design whose clock is computed ahead, without processes that wait.
module t;
  reg clk = 0;
  always #5 clk = ~clk;
  reg [7:0] count = 0;
  wire [7:0] twice = count << 1;
  wire [7:0] late, later;
  assign #1 late = twice;
  assign #2 later = late + 8'd1;
  wire [7:0] sum = later ^ count;
  reg [7:0] kept = 0;
  always @(posedge clk) begin
    count <= count + 1;
    kept <= sum;
  end
  always @(negedge clk) begin
    $display("%0t: %h %h %h %h %h", $time, twice, late, later, sum, kept);
    if (count == 8) $finish;
  end
endmodule
