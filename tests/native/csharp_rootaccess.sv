// A C++ program that reaches declarations by name, forces them, and drives an input that the design forces.
import "DPI-C" context function void note(input string text /*verilator sformat*/);

module leaf(input logic clk, input logic [7:0] in);
  logic [7:0] stage /*verilator public_flat_rw*/;
  logic [7:0] held /*verilator forceable*/;
  logic [7:0] seen /*verilator public_flat_rd*/;
  logic [7:0] rows [2:1] /*verilator public_flat_rw*/;
  logic [7:0] driven /*verilator public_flat_rw*/;
  assign driven = stage + 8'd2;
  always @(posedge clk) stage <= in;
  always_comb held = stage ^ 8'h0f;
  always_comb seen = held + rows[2];
endmodule

module t(input logic clk, input logic [7:0] in, input logic [79:0] wide, input logic [2:0] step, input logic [31:0] c /*verilator forceable*/,
         output logic [7:0] out, output logic [79:0] wideout);
  leaf u(.clk, .in);
  assign out = in + 8'd1;
  initial note("%m %0d", 7);
  assign wideout = ~wide;
  always @(posedge clk) begin
    if (step == 1) begin
      force in[3:0] = 4'hf;
      force wide = 80'h5;
    end
    if (step == 2) release in[3:0];
    if (step == 3) release wide;
  end
endmodule
