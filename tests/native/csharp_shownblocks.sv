// What a combinational block prints or reports comes when the block runs, also if only an input of another of its statements
// has changed. The design is large enough for VeloSim to skip logic whose inputs are the same.
module mix(input clk, input go, input [31:0] seed, a, b, c, output logic [31:0] y);
  logic [31:0] r, w;
  initial r = seed;
  always_ff @(posedge clk) if (go) r <= r * 32'd5 + y;
  always_comb begin
    w = r ^ (a >> b[3:0]);
    if (r[2]) w = w + c * 32'd7;
    for (int k = 0; k < 4; k++) if (a[k]) w = w ^ (b << k);
  end
  always_comb y = w + (a & c);
endmodule

module t;
  bit clk;
  bit [7:0] n;
  bit a, b, early = 1;
  wire [31:0] y0, y1, y2, y3, y4, y5, y6, y7, y8, y9, y10, y11, y12, y13, y14, y15, y16, y17, y18, y19, y20, y21, y22, y23;
  logic [31:0] x, z, z1, z2;
  always #5 clk = ~clk;
  always_ff @(posedge clk) begin
    n <= n + 1;
    if (n == 3) begin a <= 1; b <= 1; end
    if (n == 9) b <= 0;
    if (n == 2) early <= 0;
  end
  // Only number 13 still changes after a few cycles.
  mix u0(clk, early, 32'h369d035, y1, y2, y3, y0);
  mix u1(clk, early, 32'h48d159c, y2, y3, y4, y1);
  mix u2(clk, early, 32'h5b05b03, y3, y4, y5, y2);
  mix u3(clk, early, 32'h6d3a06a, y4, y5, y6, y3);
  mix u4(clk, early, 32'h7f6e5d1, y5, y6, y7, y4);
  mix u5(clk, early, 32'h91a2b38, y6, y7, y8, y5);
  mix u6(clk, early, 32'ha3d709f, y7, y8, y9, y6);
  mix u7(clk, early, 32'hb60b606, y8, y9, y10, y7);
  mix u8(clk, early, 32'hc83fb6d, y9, y10, y11, y8);
  mix u9(clk, early, 32'hda740d4, y10, y11, y12, y9);
  mix u10(clk, early, 32'heca863b, y11, y12, 32'd8, y10);
  mix u11(clk, early, 32'hfedcba2, y12, 32'd8, 32'd2, y11);
  mix u12(clk, early, 32'h11111109, 32'd8, 32'd2, 32'd3, y12);
  mix u13(clk, 1'b1, 32'h12345670, y14, y15, y16, y13);
  mix u14(clk, early, 32'h13579bd7, y15, y16, y17, y14);
  mix u15(clk, early, 32'h147ae13e, y16, y17, y18, y15);
  mix u16(clk, early, 32'h159e26a5, y17, y18, y19, y16);
  mix u17(clk, early, 32'h16c16c0c, y18, y19, y20, y17);
  mix u18(clk, early, 32'h17e4b173, y19, y20, y21, y18);
  mix u19(clk, early, 32'h1907f6da, y20, y21, y22, y19);
  mix u20(clk, early, 32'h1a2b3c41, y21, y22, y23, y20);
  mix u21(clk, early, 32'h1b4e81a8, y22, y23, 32'd5, y21);
  mix u22(clk, early, 32'h1c71c70f, y23, 32'd5, 32'd6, y22);
  mix u23(clk, early, 32'h1d950c76, 32'd5, 32'd6, 32'd7, y23);

  always_comb begin
    unique case (1'b1)
      a: x = 32'd1;
      b: x = 32'd2;
      default: x = 32'd0;
    endcase
    z = y13 * 32'd7;
    for (int k = 0; k < 8; k++) if (y13[k]) z = z ^ (y13 << k);
  end
  always_comb begin
    if (a) $display("shown %0t", $time);
    z1 = y13 * 32'd5;
    for (int k = 0; k < 8; k++) if (y13[k]) z1 = z1 ^ (y13 << k);
  end
  always_comb begin
    assert (!a) else $display("assert %0t", $time);
    z2 = y13 * 32'd3;
    for (int k = 0; k < 8; k++) if (y13[k]) z2 = z2 ^ (y13 << k);
  end
  always @(negedge clk) $display("%0d %0d %h", n, x, z + z1 + z2 + y0);
  initial begin
    #61 $assertoff;   // what is violated then isn't reported, but is again once the block runs after $asserton
    #20 $asserton;
    #20 $finish;
  end
endmodule
