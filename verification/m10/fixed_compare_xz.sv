module t;
  logic [3:0] a [0:1];
  logic [3:0] b [3:2];
  initial begin
    a[0]=4'bx001; a[1]=4'b0010;
    b[3]=4'bx001; b[2]=4'b0010;
    if ((a == b) !== 1'bx || (a != b) !== 1'bx || a !== b) $stop;
    b[3]=4'bz001;
    if (a === b || (a != b) !== 1'bx) $stop;
    b[2]=4'b0000;
    if ((a == b) !== 1'b0 || (a != b) !== 1'b1) $stop;
    $display("*-* All Finished *-*");
    $finish;
  end
endmodule
