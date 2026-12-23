// VSIM-M10-QUAL-208. Exercise explicit logic X at three widths.
// A two-state bit declaration and known values ignore the reset stream.
module t;
  logic [63:0] wide = 'x;
  reg [6:0] narrow = 'X;
  logic one = 'x;
  bit [7:0] plain = 'x;
  logic [3:0] known = 4'hb;
  initial begin
    if(plain!=0 || known!=11) $stop;
    $display("%b%b%b",wide,narrow,one);
    $finish;
  end
endmodule
