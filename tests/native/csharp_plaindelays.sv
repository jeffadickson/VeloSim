// A test bench whose delays could all be compiled into the model, around logic that is too much to run after every change.
module t;
  logic clk = 0, rst = 1;
  logic [31:0] q [0:63], a [0:63];
  int n = 0;
  logic [31:0] s = 0;
  always #5 clk = ~clk;
  initial begin
    #22 rst = 0;
    #500 q[3] = 32'h1234;
    #30000;
    $display("PLAIN_DELAYS %h %0d %0t", s, n, $time);
    $finish;
  end
  initial begin #301 s = 5; #40 s = s + a[7]; end
  for (genvar i = 0; i < 64; i++) begin
    assign a[i] = ((q[i] ^ (q[i] >> 3)) + 32'(i)) * (q[i] | 1);
  end
  always @(posedge clk) if (rst) for (int i = 0; i < 64; i++) q[i] <= 32'(i); else q[n[5:0]] <= a[n[5:0]] * 3;
  always @(posedge clk) if (rst) n <= 0; else begin n <= n + 1; s <= s ^ a[n[5:0]]; end
endmodule
