// A concatenation below the last unpacked axis is one packed word.
module t;
  typedef struct packed {bit a; bit [1:0] b;} pair_t;
  bit [2:0] up[2]={{1'b1,2'b01},{1'b0,2'b10}};
  bit [2:0] dn[7:6]='{{2'b01,1'b1},{1'b1,{1'b1,1'b0}}};
  pair_t words[2]={{1'b0,2'b01},{1'b1,2'b11}};
  initial begin
    #1;
    if (up[0]!==5 || up[1]!==2) $stop;
    if (dn[7]!==3 || dn[6]!==6) $stop;
    if (words[0]!==1 || words[1]!==7) $stop;
    words={{up[0][0],dn[6][1:0]},{up[1][1],dn[7][1:0]}};
    if (words[0]!==6 || words[1]!==7) $stop;
    up={{up[1][2:1],1'b1},{up[0][1:0],1'b0}};
    if (up[0]!==3 || up[1]!==2) $stop;
    $display("WORDINIT_OK");
    $finish;
  end
endmodule
