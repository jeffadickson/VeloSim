// Dividing an assignment by bits keeps what goes beyond the width of its operands: '1 fills every bit, and a sum has a carry.
module t;
  logic clk = 0; logic [7:0] n = 0;
  logic [199:0] a, b, c;
  logic [32:0] p, q; logic [33:0] sum, half, less, twice; logic [31:0] low; logic top, up;
  always #5 clk = !clk;
  always @(posedge clk) n <= n + 1;
  always_comb begin
    a = n[0] ? '1 : {c[99:0], c[199:100]};
    if (n[1]) a[70:3] = '1;
  end
  assign b = n[2] ? {a[199:120], a[119:0] ^ 120'(n)} : '1;
  assign c = {b[99:50], 50'(n), 100'h123456789abcdef0123456789 + n};
  // Logic that looks like a loop until the carries and the sums are divided
  assign p = {n[0], 31'(n) ^ {30'b0, top}, n[1]};
  assign q = {n[1], ~32'(n)};
  assign sum = $unsigned(p) + $unsigned(q);
  assign half = (p + q) >> 1;
  assign less = p - q;
  assign twice = n[3] ? p << 1 : {1'b0, q} + 1;
  assign low = sum[32:1] ^ half[31:0];
  assign {up, top} = {sum[33] ^ half[32] ^ less[33] ^ twice[33], n[4]};
  always @(negedge clk) begin
    $display("%h %h %h", a, b, c);
    $display("%h %h %h %h %h %b", sum, half, less, twice, low, up);
    if (n == 40) $finish;
  end
endmodule
