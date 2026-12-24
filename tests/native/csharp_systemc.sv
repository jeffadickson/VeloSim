// Every kind of SystemC pin, plus delays, a clock and a failure. The program is csharp_systemc.cpp.
`timescale 1ns/1ps
module t (
    input clk,
    input [4:0] narrow,
    input [15:0] half,
    input [39:0] quad,
    input [99:0] wide,
    input real number,
    input shortreal single,
    input [6:0] rows[3][2],
    input [3:0] nibbles[5:2],
    input bad,
    output [4:0] narrow_o,
    output [15:0] half_o,
    output [39:0] quad_o,
    output [99:0] wide_o,
    output real number_o,
    output shortreal single_o,
    output [6:0] rows_o[3][2],
    output [3:0] lowest,
    output reg [1:0] phase,
    output int count,
    output [4:0] first
);
  assign narrow_o = narrow + 5'd1;
  assign half_o = half ^ 16'h8001;
  assign quad_o = quad - 40'd1;
  assign wide_o = {wide[0], wide[99:1]};
  assign number_o = number * 2.0;
  assign single_o = single;
  for (genvar i = 0; i < 3; ++i)
    for (genvar j = 0; j < 2; ++j) assign rows_o[i][j] = rows[2-i][1-j];
  assign lowest = nibbles[2];
  initial begin
    phase = 0;
    #7 phase = 1;
    #5 phase = 2;
  end
  // The pins have their values before the initial blocks run.
  reg [4:0] seen;
  initial seen = narrow;
  assign first = seen;
  initial count = 0;
  always @(posedge clk) count <= count + 1;
  always @(posedge bad) $stop;
endmodule
