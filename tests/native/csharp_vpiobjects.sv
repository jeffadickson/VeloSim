// VPI objects: public markers, struct members, arrays, force and release, packages and parameters.
// The host is csharp_vpiobjects.cpp. It stops the test at the first wrong result.
package limits;
  parameter int DEPTH = 5;
endpackage

module t(input clk, input [7:0] d /*verilator public_flat_rw*/,
         input [7:0] name /*verilator public_flat_rw*/, input [7:0] t0 /*verilator public_flat_rw*/,
         input [7:0] s0 /*verilator public_flat_rw*/);
  typedef struct {
    logic [7:0] low;
    logic [15:0] high;
  } pair_t;

  parameter string NAME = "vpi";
  logic hidden = 1;
  logic [7:0] narrow /*verilator public_flat_rw*/ = 8'h12;
  logic [7:0] fixed /*verilator public_flat_rd*/ = 8'h34;
  logic [99:0] wide /*verilator public_flat_rw*/ = '0;
  logic [7:0] up[0:3] /*verilator public_flat_rw*/;
  logic [7:0] down[3:0] /*verilator public_flat_rw*/;
  pair_t pair /*verilator public_flat_rw*/;
  pair_t pairs[1:0] /*verilator public_flat_rw*/;
  logic [7:0] driver /*verilator public_flat_rw*/ = 8'h0f;
  wire [7:0] net /*verilator public_flat_rw*/ /*verilator forceable*/;
  logic [7:0] assigned /*verilator public_flat_rw*/;
  int seen /*verilator public_flat_rd*/ = 0;
  int net_forced /*verilator public_flat_rd*/;
  int sources /*verilator public_flat_rd*/;
  int drive_zero /*verilator public_flat_rd*/;
  int drive_one /*verilator public_flat_rd*/;
  bit multiple;
  assign net = driver;
  always_comb multiple = $countdrivers(net[0], net_forced, sources, drive_zero, drive_one);
  assign assigned = driver;

  initial begin
    for (int i = 0; i < 4; ++i) begin
      up[i] = 8'(i + 1);
      down[i] = 8'(i + 1);
    end
    force assigned = 8'hee;
  end

  // What the design sees after the host has written.
  always @(posedge clk) begin
    seen <= seen + 1;
    if (seen == 0) begin
      if (pair.low != 8'h55 || pair.high != 16'h1234 || pairs[1].high != 16'habcd || pairs[0].high != 0) $stop;
      if (up[2] != 8'h77 || wide != 100'h5_89abcdef_01234567) $stop;
      if (net != 8'hf0 || assigned != 8'hee) $stop;
      // A release hands the variable back to its continuous assignment at once.
      release assigned;
      if (assigned != 8'h0f) $stop;
    end
  end
endmodule
