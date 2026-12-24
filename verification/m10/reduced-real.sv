module t;
  real samples[2];



  initial begin






    samples[0] = -2;
    samples[1] = 1.25;
    if (samples[0] + samples[1] != -0.75) $stop;
    $display("SUM_CHECKED");
    $finish;
  end
endmodule
