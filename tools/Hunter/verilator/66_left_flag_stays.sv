// The minus sign of one field, as in `%-6h`, also moves later fields with a width and values without a format to the left.
// In Verilator 5.050: wrong result, with and without -O0. Each line should show the same number twice.
module t;
  string s, u; logic [7:0] a = 8'd90; logic [32:0] x = 7;
  initial begin #1 s = $sformatf("%-6h%4d", a, a); $display("%0d 1", s == "5a      90"); $swrite(u, "%-6h", a, x); $display("%0d 1", u == "5a             7"); end
endmodule
