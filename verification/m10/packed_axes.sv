// VSIM-M10-QUAL-105. Ascending outer index selects the most
// significant nibble first. A row assignment must leave its peer intact.
module t;
  logic [2:3][5:2] a;
  logic [1:0][3:0] b;
  int i;
  initial begin
    if ($dimensions(a)!=2 || $left(a,1)!=2 || $right(a,1)!=3 ||
        $left(a,2)!=5 || $right(a,2)!=2 || $bits(a)!=8) $stop;
    for(i=0;i<256;i++) begin
      a=i;
      b=a;
      if(a[2] !== (i>>4) || a[3] !== (i&15)) $stop;
      if(b[1] !== a[2] || b[0] !== a[3]) $stop;
      a[3]=a[2];
      if(a !== ((i>>4)*17)) $stop;
    end
    $display("packed axes 256");
    $finish;
  end
endmodule
