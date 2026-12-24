// Explicit and implicit enumerators appear in distinct initializer cells.
module t;
  typedef enum int {FIRST=7, SECOND, LAST=31} code_t;
  const int words[1:0][0:2]='{'{FIRST,SECOND,LAST},'{LAST,FIRST,SECOND}};
  initial begin
    if (words[1][0]!=7 || words[1][1]!=8 || words[1][2]!=31) $stop;
    if (words[0][0]!=31 || words[0][1]!=7 || words[0][2]!=8) $stop;
    $display("LABELS_OK");
    $finish;
  end
endmodule
