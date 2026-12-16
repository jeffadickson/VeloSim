// One name occurs in two child instances. A variable subscript is local
// to the caller while the array declaration belongs to the selected child.
module storage #(parameter int BASE=1);
  int mem[1:0][0:2];
  initial begin
    for (int r=0; r<2; r++)
      for (int c=0; c<3; c++) mem[r][c]=BASE + 10*r + c;
  end
endmodule
module middle;
  storage #(30) inner();
endmodule
module t;
  storage #(5) left_bank();
  middle right_bank();
  initial begin
    #1;
    for (int i=0; i<2; i++)
      for (int j=0; j<3; j++) begin
        if (left_bank.mem[i][j] != 5+10*i+j) $stop;
        if (right_bank.inner.mem[i][j] != 30+10*i+j) $stop;
      end
    $display("HIER_ARRAY_OK");
    $finish;
  end
endmodule
