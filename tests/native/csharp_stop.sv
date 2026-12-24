// The unreachable marker catches a lost bare system task.
module t;
  initial begin
    $stop;
    $display("UNREACHABLE");
    $finish;
  end
endmodule
