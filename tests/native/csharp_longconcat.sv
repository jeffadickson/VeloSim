// Concatenations of 1,280 parts, which would overflow a C++ compiler's stack as one chain of calls.
`define P4(n)   a[n], a[n+1], a[n+2], a[n+3]
`define P20(n)  `P4(n), `P4(n+4), `P4(n+8), `P4(n+12), `P4(n+16)
`define P80(n)  `P20(n), `P20(n+20), `P20(n+40), `P20(n+60)
`define P320(n) `P80(n), `P80(n+80), `P80(n+160), `P80(n+240)
`define Q4(n)   c[n], b[n+:70], c[n+1], b[n]
`define Q20(n)  `Q4(n), `Q4(n+4), `Q4(n+8), `Q4(n+12), `Q4(n+16)
`define Q80(n)  `Q20(n), `Q20(n+20), `Q20(n+40), `Q20(n+60)
module t;
  logic [1279:0] a, r, s;
  logic [399:0] b;
  logic [2:0] c[82];
  logic [40*77-1:0] q;
  int bad = 0, at;
  assign r = {`P320(0), `P320(320), `P320(640), `P320(960)};
  assign s = {<<{`P320(0), `P320(320), `P320(640), `P320(960)}};
  assign q = {`Q80(0), `Q80(1)};
  initial begin
    for (int i = 0; i < 1280; i++) a[i] = (i * i) % 7 < 3;
    for (int i = 0; i < 400; i++) b[i] = (i * i) % 11 < 5;
    foreach (c[i]) c[i] = 3'(i * 5);
    #1;
    for (int i = 0; i < 1280; i++) if (r[1279-i] != a[i] || s[i] != a[i]) bad++;
    at = 40 * 77;
    for (int k = 0; k < 40; k++) begin
      int n;
      n = k < 20 ? 4 * k : 4 * (k - 20) + 1;
      at -= 77;
      if (q[at] != b[n] || q[at+1+:3] != c[n+1] || q[at+4+:70] != b[n+:70] || q[at+74+:3] != c[n]) bad++;
    end
    $display("%0d %h", bad, q[99:0]);
    $display("LONGCONCAT_OK");
    $finish;
  end
endmodule
