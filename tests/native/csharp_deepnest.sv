// Nested deeper than the generator can follow with the 256 KB of stack that this probe gives it
`define ARM1(i) if (key == (i)) found = 8'(i) ^ 8'h5a; else
`define ARM8(i) `ARM1(i) `ARM1(i+1) `ARM1(i+2) `ARM1(i+3) `ARM1(i+4) `ARM1(i+5) `ARM1(i+6) `ARM1(i+7)
`define ARM64(i) `ARM8(i) `ARM8(i+8) `ARM8(i+16) `ARM8(i+24) `ARM8(i+32) `ARM8(i+40) `ARM8(i+48) `ARM8(i+56)
`define OPEN8 (seed ^ (seed ^ (seed ^ (seed ^ (seed ^ (seed ^ (seed ^ (seed ^
`define SHUT8 ))))))))
module top;
  logic [7:0] key = 0, found;
  logic [7:0] seed = 8'h3c, mixed;
  int errors = 0;
  // 192 branches, each inside the one before
  always_comb `ARM64(0) `ARM64(64) `ARM64(128) found = 8'hff;
  assign mixed = `OPEN8 `OPEN8 `OPEN8 `OPEN8 `OPEN8 `OPEN8 key `SHUT8 `SHUT8 `SHUT8 `SHUT8 `SHUT8 `SHUT8;
  initial begin
    for (int i = 0; i < 200; ++i) begin
      key = 8'(i);
      #1;
      if (found !== (i < 192 ? 8'(i) ^ 8'h5a : 8'hff)) errors++;
      if (mixed !== key) errors++;
    end
    if (errors == 0) $display("DEEPNEST_OK");
    else $display("%0d errors", errors);
    $finish;
  end
endmodule
