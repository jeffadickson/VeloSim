// VSIM-M10-QUAL-042. A bad coordinate must never reach an adjacent row.
module t(input bit clk, input int r, input int c, input int v,
         output int selected, output int lo, output int hi);
  int a[-1:1][-2:2];
  always @(posedge clk) begin
    a[r][c] = v;
    selected = a[r][c];
    lo = a[-1][2];
    hi = a[0][-2];
  end
endmodule
