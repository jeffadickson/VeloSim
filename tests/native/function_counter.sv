module t;
  function automatic int next();
    static int count = 4;
    int tmp;
    ++count;
    tmp = count;
    return tmp;
  endfunction
  initial begin
    int n;
    for (int i=0; i<3; i++) begin
      n = next();
      $display("%0d", n);
    end
    $finish;
  end
endmodule
