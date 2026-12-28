// A bit of a `tri0` net that nothing drives is 0 (IEEE 1800-2023 6.6.5), but `net === 1'bz` says that it floats. `tri1` is right.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  logic on = 0; tri0 [3:0] n; tri1 [3:0] o; wire [3:0] f, g;
  assign n[2:1] = on ? 2'd3 : 2'bz; assign o[2:1] = on ? 2'd0 : 2'bz;
  for (genvar i = 0; i < 4; i++) begin assign f[i] = n[i] === 1'bz; assign g[i] = o[i] === 1'bz; end
  initial begin #1 `C(n, 0) `C(f, 0) `C(o, 15) `C(g, 0) on = 1; #1 `C(n, 6) `C(f, 0) `C(o, 9) `C(g, 0) end
endmodule
