module t;
  typedef int row_t[8];
  function automatic row_t make();
    static int pos = 0;
    row_t tmp;
    ++pos;
    tmp[pos] = pos + 10;
    return tmp;
  endfunction
  function automatic void check_rows();
    for (int i=0; i<3; ++i) begin
      row_t row = make();
      $display("%0d %0d %0d %0d", $high(row), row[1], row[2], row[3]);
    end
  endfunction
  initial begin
    check_rows();
    $finish;
  end
endmodule
