module t(input logic [3:0] data, input logic a, b,
         output logic [31:0] selected, ones);
  assign selected = $countbits(data, a, b, a);
  assign ones = $countones(data);
endmodule
