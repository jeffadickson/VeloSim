// More than 131,072 variables, which is more than Clang can set in one constructor.
module cell_of #(parameter int I = 0)(input logic go);
  logic [15:0] a, b, c, d;
  always @(posedge go) begin a = 16'(I); b = a ^ 16'h5a5a; c = b + 1; d = {c[7:0], c[15:8]}; end
endmodule
module t;
  logic go = 0;
  for (genvar g = 0; g < 180; g++) for (genvar h = 0; h < 190; h++) begin : cells
    cell_of #(.I(g * 200 + h)) c(.go);
  end
  initial begin
    // Waits need the scheduler, which is set up after the variables.
    #1 go = 1;
    #1 $display("%h %h", genblk1[3].cells[7].c.d, genblk1[179].cells[189].c.d);
    $display("MANYSIGNALS_OK");
    $finish;
  end
endmodule
