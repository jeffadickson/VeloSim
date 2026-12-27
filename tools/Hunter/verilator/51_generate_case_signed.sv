// A `case` among module items (a generate block) takes `default`, though a signed constant equals an item.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
`define C(got, want) $display("%0h %0h", got, want);
module t;
  localparam logic signed [0:0] A = 1'sd1;
  localparam logic signed [3:0] B = -4'sd3;
  int y, z, w;
  case (A) A: assign y = 1; 2'd2: assign y = 2; default: assign y = 3; endcase
  case (B) 8'd1: assign z = 1; B: assign z = 2; default: assign z = 3; endcase
  case (B) 8'sd1: assign w = 1; B: assign w = 2; default: assign w = 3; endcase
  initial begin #1 `C(y, 1) `C(z, 2) `C(w, 2) end
endmodule
