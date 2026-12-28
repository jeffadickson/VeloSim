// `%c` of 0 ends the printed text: what follows it, the end of the line too, is missing.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
module t;
  initial begin #1 $display("%c7 7", 8'd0); $display("8 8"); end
endmodule
