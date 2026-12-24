module t;
  real samples[2];
  // vsim:begin noise
  int idle;
  // vsim:end noise
  initial begin
    // vsim:begin noise
    repeat (32) begin
      idle = idle + 1;
      if (idle < 0) $stop;
    end
    // vsim:end noise
    samples[0] = -2;
    samples[1] = 1.25;
    if (samples[0] + samples[1] != -0.75) $stop;
    $display("SUM_CHECKED");
    $finish;
  end
endmodule
