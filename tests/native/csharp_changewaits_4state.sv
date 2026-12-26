// Processes that wait for changes, with guards, and values scheduled before the first clock edge.
module starts(input clk);
  reg [7:0] q, r; reg [7:0] n = 0; 
  initial begin q <= 8'd5; r = 1; end
  always @(posedge clk) begin n <= n + 1; $display("starts %0t? %0d %0d", n, q, r); end
endmodule

module level(input clk);
  reg [7:0] n = 0, m; wire [7:0] w = n / 2;
  always @(w) begin $display("level w %0d", w); m = w + 1; end
  always @(posedge clk) begin n <= n + 1; end
endmodule

module counts(input clk);
  reg [7:0] n = 0, a, b, cnt = 0, m = 0, e = 0; wire [7:0] w = n / 2; reg en; integer k = 0; real x = 0; string s = "";
  reg [31:0] rip = 0;
  always @* a <= n + 1;
  always @(w) cnt = cnt + 1;
  always @(posedge clk ) if (n[0]) m <= m + 1;
  always @(w or posedge clk) e = e + 1;
  always @(posedge clk) x <= x + 0.5;
  always @(x) begin s = {s, "x"}; k = k + 1; end
  always_comb begin b = a; b = b + 1; if (b == 5) $display("counts b five"); end
  genvar g; for (g = 1; g < 32; g = g + 1) begin : r always @(negedge rip[g-1]) rip[g] = ~rip[g]; end
  always @(posedge clk) rip[0] = ~rip[0];
  always @(posedge clk) begin n <= n + 1; if (n) $display("counts %0d %0d %0d %0d %0d %0d %f %s", n, a, b, cnt, m, k, x, s); end
endmodule

module guards(input clk);
  reg [3:0] n = 0, m = 0, d = 0, q = 0, late; reg [2:0] start = 0; reg div = 0;
  always @(posedge clk) begin n <= n + 1; div = ~div; d <= n; end
  // The blocking clock runs this before the scheduled value of d is stored.
  always @(posedge div) q <= d;
  always @(posedge clk iff n[1]) m <= m + 1;
  // A chain of events that ends before any scheduled value is stored.
  always @(n) start = n > 2 ? 3 : 0;
  always @(start) if (start) start = start - 1;
  always_comb if (n == 5) $display("guards five %0d", d);
  always @(negedge clk) $display("guards %0d %0d %0d %0d", n, m, q, start);
endmodule

module csharp_changewaits_4state(input clk);
  starts a(clk); level b(clk); counts c(clk); guards d(clk);
  int steps = 0;
  always @(posedge clk) begin steps <= steps + 1; if (steps == 17) $finish; end
endmodule
