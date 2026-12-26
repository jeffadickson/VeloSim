// Drives of clocking outputs before, at and after the clocking event: the last drive wins (IEEE 1800-2023 14.16).
// A drive made during the skew of an earlier one counts too.
`timescale 1ns/100ps
module d1; logic clk = 0; always #5 clk = ~clk; logic [7:0] a = 0, b = 0, c = 0; logic [7:0] x = 0; logic [7:0] r = 0; int cyc = 0;
  always @(posedge clk) begin cyc <= cyc + 1; x <= x + 3; end
  default clocking cb @(posedge clk); input x; output a; output #4 b; output c; endclocking
  function automatic void f(input logic [3:0] v); cb.a[3:0] <= v; cb.b[cyc[1:0] +: 2] <= v[1:0]; endfunction
  initial begin
    @(posedge clk); #3 cb.a <= 8'h11; cb.a[7:4] <= 4'h5; cb.a[1] <= 1;
    @(posedge clk); #3 cb.a <= 8'hff; #1 cb.a[3] <= 0; cb.b <= 8'haa; @(negedge clk); cb.a[7] <= 0; cb.c <= x;
    @(posedge clk); cb.a <= 8'h77; cb.b[0] <= 1;
    @(cb); cb.a <= 8'h33; cb.c <= cb.x;
    @(cb); #3 f(4'h9); @(negedge clk); f(4'h6);
    ##2; cb.a <= 8'h44; #1 cb.a[0] <= 1; ##1 cb.a[7:6] <= 2'b11; cb.b <= ##2 8'h99;
    #3 cb.a[6] <= 0;
  end
  initial begin #0.5; repeat (150) begin $display("%0t %h %h %h %h", int'($realtime * 10), a, b, c, cb.x); #1; end  end
endmodule
module d5; logic clk = 0; always #5 clk = ~clk; logic [7:0] a = 0, b = 0;
  clocking cb @(posedge clk); output a; output #4 b; endclocking
  initial begin
    @(posedge clk); #3 cb.a <= 8'h0f; cb.b <= 8'h0f; @(cb) cb.a[1] <= 0; cb.b[1] <= 0; @(posedge clk); #3 cb.a <= 8'h55; @(posedge clk) cb.a <= 8'h66; cb.a[0] <= 1;
    #3 cb.a <= 8'h12; @(cb); cb.a <= 8'h77; #3 cb.a <= 1; @(posedge clk) cb.a[4] <= 1;
  end
  initial begin #2; repeat (18) begin #5 $display("%0t %h %h", $time, a, b); end  end
endmodule
module d7; logic clk = 0; always #5 clk = ~clk; logic [7:0] b = 0;
  clocking cb @(posedge clk); output #4 b; endclocking
  initial begin @(posedge clk); #3 cb.b <= 1; @(posedge clk); #3 cb.b <= 2; @(posedge clk); #6 cb.b <= 3; @(posedge clk); #6 cb.b <= 4; end
  initial begin #2; repeat (12) begin #5 $display("%0t %h", $time, b); end  end
endmodule
module csharp_clockingorder;
  d1 u_d1();
  d5 u_d5();
  d7 u_d7();
  initial #400 $finish;
endmodule
