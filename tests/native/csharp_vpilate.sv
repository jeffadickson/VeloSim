// A model with VPI skips logic whose inputs did not change. The host (csharp_vpilate.cpp) starts listening late in
// the run, writes signals between and during its callbacks, and must still see every value.
module stage(input clk, input [7:0] a /*verilator public_flat_rd*/, output logic [7:0] q);
  logic [7:0] next;
  assign next = a + 8'd1;
  always_ff @(posedge clk) q <= next;
endmodule

module t(input clk, input [7:0] d, output [7:0] y);
  logic [7:0] knob /*verilator public_flat_rw*/ = 0;  // Only the host writes this
  logic [7:0] count /*verilator public_flat_rw*/ = 0; // The design and the host write this
  logic [7:0] beat /*verilator public_flat_rw*/ = 0;  // Scheduled by a process that waits
  wire [7:0] beats = beat ^ 8'h55;
  wire [7:0] beaten /*verilator public_flat_rd*/ = beats;
  logic [7:0] table_[0:3] /*verilator public_flat_rw*/;
  wire [7:0] mixed = (d ^ knob) + table_[count[1:0]];
  wire [7:0] first, second;
  wire [7:0] shown /*verilator public_flat_rd*/ = second - knob;
  // Two copies in a row, one of them hidden
  wire [7:0] hidden = shown;
  wire [7:0] copy /*verilator public_flat_rd*/ = hidden;
  stage one(.clk, .a(mixed), .q(first));
  stage two(.clk, .a(first), .q(second));
  assign y = copy;
  initial foreach (table_[i]) table_[i] = 8'(i * 3);
  always_ff @(posedge clk) count <= count + 1;
  initial forever @(posedge clk) beat <= beat + 2;
endmodule
