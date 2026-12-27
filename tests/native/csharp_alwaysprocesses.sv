// process::self() in clocked and combinational logic next to initial blocks that only wait
module t;
  bit clk, seen; int k, n; logic [3:0] c, d;
  process first, again;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin
    k <= k + (process::self() != null ? 1 : 2);
    if (first == null) first = process::self(); else again = process::self();
  end
  function automatic bit inside_process(); return process::self() != null; endfunction
  always_comb d = c + (inside_process() ? 4'd1 : 4'd2);
  initial begin #2 c = 3; #30 c = 7; end
  initial begin process p = process::self(); #12 n = p == process::self() ? 1 : 2; end
  initial begin @(posedge clk); @(posedge clk); seen = 1; end
  initial begin #47 $display("%0d %0d %0d %b %b %s", k, n, d, seen, first == again, first.status().name()); $finish; end
endmodule
