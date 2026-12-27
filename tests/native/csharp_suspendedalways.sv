// Suspending, resuming and killing always blocks, and what their process says between two runs
module t; bit clk, clk2; int k, m; process p, q;
 always #5 clk = ~clk;
 always_ff @(posedge clk) begin if (p == null) p = process::self(); k <= k + 1; end
 always @(posedge clk) begin if (q == null) q = process::self(); m = m + 1; end
 initial begin
   #7 $display("%0d %0d %s %s", k, m, p.status().name(), q.status().name());
   p.suspend(); q.suspend(); $display("%s %s", p.status().name(), q.status().name());
   #20 $display("%0d %0d %s %s", k, m, p.status().name(), q.status().name());
   p.resume(); q.resume(); $display("%s %s", p.status().name(), q.status().name());
   #20 $display("%0d %0d %s %s", k, m, p.status().name(), q.status().name());
   p.kill(); q.kill();
   #20 $display("%0d %0d %s %s", k, m, p.status().name(), q.status().name());
   $finish; end
endmodule
