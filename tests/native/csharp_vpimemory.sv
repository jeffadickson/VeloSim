// The host (csharp_vpimemory.cpp) writes elements and registers that the design schedules as well. What it wrote
// must stay until the design stores something new there. No process waits here, unlike in csharp_vpilate.sv.
module t(input clk, input we, input [2:0] at, input [7:0] d, output [7:0] q, output [7:0] sum);
  logic [7:0] file[0:7] /*verilator public_flat_rw*/;
  logic [7:0] hidden[0:7];
  logic [7:0] held /*verilator public_flat_rw*/ = 0;
  logic [7:0] all;
  always_ff @(posedge clk) begin
    if (we) begin
      file[at] <= d;
      hidden[at] <= d;
    end
    if (we && at == 0) held <= d;
  end
  always_comb begin
    all = held;
    for (int i = 0; i < 8; ++i) all = all + file[i] + hidden[i];
  end
  assign sum = all;
  assign q = file[at];
endmodule
