// Mix both directions and nonzero bounds. Partial writes must leave
// untouched siblings alone and a default array must be copied by value.
module t;
  int a[2:1][4:6];
  int row[4:6];
  int b[1:4];
  int c[3:0];
  int keyed[-2:0];
  initial begin
    a='{2{'{3{9}}}};
    a[2]='{10,20,30};
    if (a[2][4]!=10 || a[2][5]!=20 || a[2][6]!=30 || a[1][4]!=9) $stop;
    row='{11,22,33};
    a='{1:'{5:99,default:5},default:row};
    row[4]=42;
    if (a[2][4]!=11 || a[2][5]!=22 || a[2][6]!=33) $stop;
    if (a[1][4]!=5 || a[1][5]!=99 || a[1][6]!=5) $stop;
    b='{2{1,2}};
    c='{default:100};
    c[2:1]=b[2:3];
    if (c[3]!=100 || c[2]!=2 || c[1]!=1 || c[0]!=100) $stop;
    keyed='{-2:8,0:7,default:6};
    if (keyed[-2]!=8 || keyed[-1]!=6 || keyed[0]!=7) $stop;
    $display("FIXED_PATTERNS_OK");
    $finish;
  end
endmodule
