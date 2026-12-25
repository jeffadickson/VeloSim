// More than a thousand gated clocks, with resets that act at once.
module gated #(parameter int I = 0)(input logic clk, en, rst, output logic [7:0] n);
  wire own = clk & en;
  always_ff @(posedge own or posedge rst)
    if (rst) n <= 8'(I); else n <= n + 1;
endmodule
module t;
  localparam int N = 1100;
  logic clk = 0, rst = 0;
  logic [N-1:0] en = '0;
  wire [7:0] n[N];
  for (genvar g = 0; g < N; g++) begin : cells
    gated #(.I(g)) c(.clk, .en(en[g]), .rst, .n(n[g]));
  end
  // Logic that calls C code makes the model recalculate everything at once.
  import "DPI-C" function int abs(input int x);
  int distance, from = 0;
  always_comb distance = abs(from);
  int sum;
  initial begin
    #1 rst = 1; #1 rst = 0;
    for (int i = 0; i < 4; i++) begin
      for (int k = 0; k < N; k++) en[k] = k % (i + 1) == 0;
      #1 clk = 1; #1 clk = 0;
      sum = 0;
      foreach (n[k]) sum += n[k];
      $display("%0d %0d %0d %0d %0d", i, n[0], n[6], n[1099], sum);
    end
    rst = 1; #1 $display("%0d %0d", n[6], n[1099]);
    $display("MANYCLOCKS_OK");
    $finish;
  end
endmodule
