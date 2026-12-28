// A bit of a wire that is 0 counts as floating in `wire === 1'bz` if the wire is only a copy of another signal. A 1 is right.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic on = 0; logic [3:0] v = 5; tri [3:0] n; wire [3:0] m, k, f, g;
  assign n[1:0] = 2'd1; assign n[3:2] = on ? 2'd1 : 2'bz; assign m = n; assign k = v;
  for (genvar i = 0; i < 4; i++) begin assign f[i] = m[i] === 1'bz; assign g[i] = k[i] === 1'bz; end
  initial begin #1 `C(f, 4'hc) `C(g, 0) on = 1; v = 2; #1 `C(f, 0) `C(g, 0) end
endmodule
