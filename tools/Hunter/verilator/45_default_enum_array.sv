// `'{default: '{default: C}}` for arrays of packed arrays of an enumeration.
// In Verilator 5.050: refusal, with and without -O0. Each line should show the same number twice.
`define C(g,w) $display("%0h %0h",g,w);
module t; typedef enum logic [1:0] {A,B,C} e_t; e_t a[3]='{default:B}; e_t [2:0] p='{default:B}; e_t [1:0] m[2]='{default:'{default:C}}; initial begin #1 `C(a[1],B) `C(p,6'h15) `C(m[1],4'ha) end endmodule
