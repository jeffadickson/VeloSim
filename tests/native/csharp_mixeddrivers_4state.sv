// Some bits of a variable have an assign, others an always_comb. No bit may become z or x in between.
module t(input clk);
  logic [128:0] x, y, back;
  logic [15:0] narrow;
  logic [31:0] parity;
  logic [7:0] n = 1;
  logic [3:0] unset;
  assign x[21:0] = 22'(n);
  assign x[128:115] = {6'd3, n} ^ 14'(narrow[11:0]);
  always_comb begin
    x[114:41] = 74'(y[7:0] + back[3:0]);
    x[40:22] = 19'h5a5a5;
  end
  assign y = x;
  assign back = ~y;
  assign narrow[3:0] = n[3:0];
  always_comb narrow[11:4] = n + 8'd2;
  assign parity = {15'b0, ^x, 15'b0, ^narrow[11:0]};
  always @(posedge clk) begin
    n <= n + 3;
    $display("%h %h %h", x, narrow[11:0], parity);
    if (n == 1) $display("%p %0p %p", unset, unset, n);
    if (n > 20) $finish;
  end
endmodule
