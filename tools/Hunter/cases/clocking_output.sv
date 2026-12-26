module t; logic clk = 0, a = 0, b = 0, c = 0, d = 0, e = 0; int k = 0; logic [3:0] v = 0;
 clocking cb @(posedge clk); output #2 a, b; output #0 c, d, v; output #1 e; endclocking
 always_ff @(posedge clk) begin cb.a <= ~a; end
 task drive(input logic x); cb.b <= x; cb.d <= x; endtask
 function void set(input logic x); cb.c <= x; endfunction
 always @(posedge clk) begin k++; drive(k[0]); set(k[1]); end
 always @(posedge clk) if (k > 1) cb.v[k & 3] <= 1;
 always @(negedge clk) cb.e <= k[0];
 always #5 clk = ~clk;
 always @(a or b or c or d or e or v) $display("%0t a=%b b=%b c=%b d=%b e=%b v=%h", $time, a, b, c, d, e, v);
 initial #63 $finish;
endmodule
