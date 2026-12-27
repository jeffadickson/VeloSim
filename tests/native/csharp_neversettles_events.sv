// Two processes that wake each other without time passing
module t;
  event ping, pong;
  always @(ping) -> pong;
  always @(pong) -> ping;
  initial begin
    #3 $display("BEFORE");
    -> ping;
    #10 $display("UNREACHABLE");
    $finish;
  end
endmodule
