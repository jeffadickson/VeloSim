// Chains of 320 operands, which a C++ compiler can't read as nested brackets.
`define C4(o, x, n)  x[n] o x[n+1] o x[n+2] o x[n+3]
`define C20(o, x, n) `C4(o, x, n) o `C4(o, x, n+4) o `C4(o, x, n+8) o `C4(o, x, n+12) o `C4(o, x, n+16)
`define C80(o, x, n) `C20(o, x, n) o `C20(o, x, n+20) o `C20(o, x, n+40) o `C20(o, x, n+60)
`define CHAIN(o, x)  `C80(o, x, 0) o `C80(o, x, 80) o `C80(o, x, 160) o `C80(o, x, 240)
module t;
  logic [319:0] a;
  logic [99:0] w[320];
  logic [7:0] b[320];
  int c[320];
  logic any[320], neg[320];
  logic o, p, q, r;
  logic [99:0] ws;
  logic [7:0] sb;
  logic [15:0] sx;
  int si;
  always_comb for (int i = 0; i < 320; i++) begin
    any[i] = a[i] || c[i] > 0;
    neg[i] = a[i] & (c[i] < 0);
  end
  assign o = `CHAIN(|, a);
  assign p = `CHAIN(&&, any);
  assign q = `CHAIN(^, a);
  assign r = `CHAIN(|, neg);
  assign ws = `CHAIN(^, w);
  assign sb = `CHAIN(+, b);
  assign sx = `CHAIN(+, b);
  assign si = `CHAIN(+, c);
  initial begin
    a = '0;
    for (int i = 0; i < 320; i++) begin
      w[i] = {68'(i), 32'(i * 7)};
      b[i] = 8'(i);
      c[i] = i - 9;
    end
    #1 $display("%b%b%b%b %h %h %h %0d", o, p, q, r, ws, sb, sx, si);
    a[277] = 1; a[7] = 1; #1 $display("%b%b%b%b", o, p, q, r);
    a = '1; #1 $display("%b%b%b%b", o, p, q, r);
    $display("LONGCHAINS_OK");
    $finish;
  end
endmodule
