// `text = #4 value` in a loop ignores the delay.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; string s="a"; logic clk=0; always #5 clk=~clk; int k=0; initial repeat(3) begin @(posedge clk); s = #4 $sformatf("%0d",k+10); k=k+1; `C($time%10,9) end initial #40 $finish; endmodule
