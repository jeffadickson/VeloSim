module t;
  int x = 0;
  initial begin : p1
    #2;
    x = 1;
  end
  initial begin
    #1;
    disable p1;
    $finish;
  end
endmodule
