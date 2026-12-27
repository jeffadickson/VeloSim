// `'{default: {b, a}}` for an array of packed structures fills whole structures instead of each field.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; typedef struct packed {logic [3:0] x,y;} s_t; logic [3:0] a=3,b=9; s_t z[2]; always_comb z='{default:{b,a}}; initial begin #1 `C(z[0],8'h33) end endmodule
