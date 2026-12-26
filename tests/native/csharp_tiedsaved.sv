// A saved model with constants. What depends on them has to be the same after it is restored.
module t(input logic clk, output logic [31:0] sum);
    logic [7:0] fixed = 8'h5a;   // Without a store
    wire tied = 1'b0, on = 1'b1;
    logic [7:0] count = 0, extra = 0;
    wire dead = clk & tied, live = clk & on;
    always @(posedge dead) extra <= extra + 1;
    always @(posedge live) count <= count + 1;
    always @(posedge clk) sum <= sum * 31 + {fixed, 8'(extra), count, 8'(tied)};
endmodule
