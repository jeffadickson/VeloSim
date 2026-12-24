module t;
  logic [3:0] a [2:0];
  logic [3:0] b [1:3];
  logic [3:0] c [5:3];
  initial begin
    a[2]=1; a[1]=2; a[0]=3;
    b[1]=1; b[2]=2; b[3]=3;
    c[5]=1; c[4]=2; c[3]=3;
    if (a != b || b !== a || a !== c || !(a == c)) $stop;
    b[3]=4; c[4]=5;
    if (a == b || b === a || a === c || !(a != c)) $stop;
    $display("*-* All Finished *-*");
    $finish;
  end
endmodule
