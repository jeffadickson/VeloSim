// `'{default: ...}` for a structure with an array in it.
// In Verilator 5.050: bad C++, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; typedef struct {int a; logic [7:0] b[2];} s_t; s_t s='{default:3}; s_t m[2]='{default:'{default:4}}; s_t k[2]='{default:0}; initial begin #1 `C(s.b[1],8'd3) `C(m[1].b[0],8'd4) `C(k[1].a,0) end endmodule
