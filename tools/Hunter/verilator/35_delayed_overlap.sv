// Delayed stores to a whole vector and to parts of it end in the wrong order.
// In Verilator 5.050: wrong result, only without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic [7:0] a=0; logic clk=0; int i=2; always @(posedge clk) begin a<=#2 8'hff; a[i+:4]<=#2 4'h0; a[7:6]<=#1 2'b00; end initial begin #1 clk=1; #1 ; #0 ; #1 #1 `C(a,8'hc3) end endmodule
