module t; logic clk = 0, a = 0, b = 0, c = 0, d = 0; int k = 0;
 clocking cb @(posedge clk); output #0 a, b, c; output #1 d; endclocking
 function void set(input logic x); cb.b <= x; endfunction
 task put(input logic x); cb.c <= x; endtask
 always @(negedge clk) begin k++; cb.a <= k[0]; cb.d <= k[0]; set(k[0]); put(k[0]); end
 always #5 clk = ~clk;
 initial $monitor("%0t %b %b %b %b", $time, a, b, c, d);
 initial #43 $finish;
endmodule
