// Mixed directions require per-axis placement before any initial process.
module t;
  int cells[3:2][5:6] = '{'{11,12},'{21,22}};
  int one[1] = {9};
  int pair[1:0] = '{7,8};
  logic [7:0] bytes[2] = '{'1,8'h42};
  int linear[2][2][2] = '{'{'{0,1},'{2,3}},'{'{4,5},'{6,7}}};
  initial begin
    int i;
    if (cells[3][5]!=11 || cells[3][6]!=12 || cells[2][5]!=21 || cells[2][6]!=22) $stop;
    if (one[0]!=9 || pair[1]!=7 || pair[0]!=8) $stop;
    if (bytes[0]!=8'hff || bytes[1]!=8'h42) $stop;
    i=0;
    if (linear[1][i++][1]!=5) $stop;
    if (i!=1 || linear[0][i][0]!=2) $stop;
    $display("FIXED_INIT_OK");
    $finish;
  end
endmodule
