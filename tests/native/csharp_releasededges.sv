// Clocked blocks that store a variable at once, beside others at the same clock edge that let the
// logic settle: a release, or a call of a task that waits. What reads the variable has to follow.
module sub #(parameter int K = 3) (input logic clk, input logic [31:0] d, output logic [31:0] o);
  int k = 0;
  logic [31:0] w[41];
  always @(posedge clk) k = d * K;
  assign w[0] = k ^ 32'h55;
  for (genvar g = 0; g < 40; g++) assign w[g + 1] = {w[g][26:0], w[g][31:27]} + (w[g] ^ 32'(g * 77));
  assign o = w[40];
endmodule
module t;
  logic clk = 0;
  logic [31:0] n = 0, o1, o2, o3, sum = 0;
  logic [7:0] f, g, src = 0;
  assign f = src;
  assign g = f ^ 8'h0f;
  always #5 clk = ~clk;
  sub #(3) a(clk, n, o1);
  always @(posedge clk)
    if (n[2:0] == 1) force f = 8'h31;
    else if (n[2:0] == 3) release f;
  sub #(5) b(clk, n + 7, o2);
  task automatic later(input logic [31:0] v);
    logic [31:0] x;
    x = v + o1;
    #1 sum = x + 32'(g);
  endtask
  always @(posedge clk) if (n[2:0] == 5) later(n);
  sub #(9) c(clk, n + 9, o3);
  initial begin
    #8;
    repeat (24) begin
      $display("%0t %h %h %h %h %h", $time, o1, o2, o3, g, sum);
      #10;
    end
    $finish;
  end
  always @(negedge clk) n <= n + 1;
endmodule
