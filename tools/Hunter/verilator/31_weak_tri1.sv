// A weak driver wins against the pull of a `tri1` or `tri0` net.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; tri1 n; tri0 z; logic en=1; assign (weak0,weak1) n = en?1'b0:1'bz; assign (weak1,weak0) z = en?1'b1:1'bz; initial begin #1 `C(z,1'b0) `C(n,1'b1) en=0; #1 `C(n,1'b1) `C(z,1'b0) end endmodule
