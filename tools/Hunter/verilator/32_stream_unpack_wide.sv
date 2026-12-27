// Streams put bits in the wrong places of queue and array elements over 64 bits.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; logic [79:0] q[$]; logic [159:0] v=160'h00112233445566778899aabbccddeeff01234567; initial begin #1 {>>{q}}=v; `C(q.size(),2) `C(q[0],80'h00112233445566778899) `C(q[1],80'haabbccddeeff01234567) end endmodule
