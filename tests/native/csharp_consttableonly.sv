// The only value wider than 64 bits is a constant that nothing stores.
module t;
  logic clk = 0;
  logic [7:0] n = 0;
  logic element;
  assign element = 256'h8000_0000_0000_0001_0000_0000_0000_0000_ffff_0000_0000_0000_0000_0000_0000_0010 >> n;
  always #5 clk = ~clk;
  always @(posedge clk) n <= n + 1;
  always @(negedge clk) begin
    if (element !== (n == 255 || n == 192 || (n >= 112 && n < 128) || n == 4)) begin $display("element %0d %b", n, element); $stop; end
    if (n == 255) begin $display("ONLY_OK"); $finish; end
  end
endmodule
