// Specify parameters are constants of their module (IEEE 1800-2017 6.20.5), in delays and anywhere else.
`timescale 1ns/1ps
module dly #(parameter D = 1) (input a, output y, output z);
  assign #(tR, tF) y = a;
  assign #(tm) z = ~a;
  specify
    specparam tR = 2 * D, tF = tR + 1.5;
    specparam tm = 1:4:9;
    (a => y) = (tR, tF);
  endspecify
endmodule
module t;
  reg a = 0; wire y, z, y3, z3;
  specparam [3:0] W = 21, tEnd = 40;
  localparam signed [7:0] N = -3; specparam R = 2.5;
  dly d1(a, y, z);
  dly #(.D(3)) d3(a, y3, z3);
  reg [W-1:0] v = '1;
  always @(y or z or y3 or z3) $display("%0t y=%b z=%b y3=%b z3=%b", $realtime, y, z, y3, z3);
  initial begin
    #10 a = 1; #20 a = 0; #tEnd;
    $display("%0d %0d %0f %b %0d", W, N, R, v, $bits(W)); $finish;
  end
endmodule
