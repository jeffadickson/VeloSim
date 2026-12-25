// Constants that a program may change by the name of the C++ member, beside one that it can't see.
module unit(input logic clk, input logic [7:0] d, output logic [7:0] q);
    logic on /*verilator public_flat_rw*/ = 0;          // A register without another store
    wire tied /*verilator public_flat_rw*/ = 1'b0;      // A constant wire
    logic [3:0] level /*verilator public_flat_rd*/;     // Only read from outside
    wire hidden = 1'b0;
    wire gated = clk & on;
    always_comb level = {2'b10, on, tied};
    always @(posedge gated) q <= d;
    always @(posedge clk) if (hidden) q <= 8'hff;
endmodule
module t(input logic clk, input logic [7:0] d, output logic [7:0] q, other);
    unit u(clk, d, q);
    unit v(clk, d, other);
endmodule
