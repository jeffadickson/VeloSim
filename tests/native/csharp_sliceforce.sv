// A forced slice follows its source until released and leaves the other bits alone.
module t;
  logic [3:0] a = 4'b0000;
  logic [3:0] b = 4'b1010;
  initial begin
    force a[1:0] = b[1:0];
    if (a != 4'b0010) $stop;
    #1 b = 4'b0101;
    #1 if (a != 4'b0001) $stop;
    a = 4'b1111;
    #1 if (a != 4'b1101) $stop;
    release a[1:0];
    b = 4'b0000;
    #1 if (a != 4'b1101) $stop;
    a = 4'b0110;
    #1 if (a != 4'b0110) $stop;
    $display("SLICE_FORCE_OK");
    $finish;
  end
endmodule
