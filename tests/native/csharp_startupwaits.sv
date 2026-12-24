// Waits on several signals in one startup process, and clocks that start high.
// Waits on several signals, one of them through a hierarchical name.
module sub_o2(input clk); wire inner = clk; endmodule
module t_o2;
  logic a = 0, b = 0, lock = 0;
  always #5 a = ~a;
  always #7 b = ~b;
  sub_o2 s(b);
  logic [3:0] n = 0;
  initial begin
    repeat (3) @(posedge a);
    n <= 1;
    wait (lock == 1'b1);
    $display("%0t locked", $time);
    repeat (4) @(posedge s.inner);
    n <= 2; #1
    $display("%0t %0d", $time, n);
  end
  initial #60 lock = 1;
endmodule
// The clock starts at 1. Is there a rising edge at time 0?
module sub_c1(input clk, output reg [3:0] n); initial n = 0; always @(posedge clk) n <= n + 1; endmodule
module t_c1; reg clk = 1; always #5 clk = ~clk; wire [3:0] n, m; sub_c1 s(clk, n);
 always_comb c2 = clk; reg c2; sub_c1 s2(c2, m);
 initial begin #1 $display("%0d %0d", n, m); #5 $display("%0d %0d", n, m); #5 $display("%0d %0d", n, m); end endmodule
module t; t_o2 i_o2(); t_c1 i_c1();
  initial #400 begin $display("STARTUPWAITS_OK"); $finish; end
endmodule
