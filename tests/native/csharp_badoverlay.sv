// Ignoring bounds writes unintended entries. Reject the unsupported
// sparse subrange before creating either a model or an output file.
module t;
  int m[int];
  initial begin
    m[1]=4;
    m[5]=8;
    $writememh("bounded.mem",m,1,2);
    $finish;
  end
endmodule
