// A synchronous feedback path with a changing input on each rising edge.
module top(input logic clk, input logic reset, input logic [31:0] data,
           output logic [31:0] state);
  always_ff @(posedge clk)
    if (reset) state <= 32'h13579bdf;
    else state <= {state[24:0], state[31:25]} ^ (data + 32'h9e3779b9);
endmodule
