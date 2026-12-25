// Gives values_fuzz.cpp the two-state vectors that every model with wide signals carries.
module t(input bit clk, input bit [99:0] a, output bit [99:0] y);
  always_ff @(posedge clk) y <= y + a;
endmodule
