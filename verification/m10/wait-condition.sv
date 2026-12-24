module t;
  bit ready;
  initial begin
    wait (ready);
    $display("RESUMED %0d", $time);
    $finish;
  end
  initial #5 ready = 1;
endmodule
