// A scalar cannot initialize an unpacked allocation.
// Discarding this argument used to create an apparently valid model.
module t;
  int a[];
  initial begin
    a=new[2](17);
    $display("INVALID_SOURCE_SURVIVED");
    $finish;
  end
endmodule
