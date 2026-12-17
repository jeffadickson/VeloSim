// Binding must preserve row boundaries and ordinal positions when forwarding.
module sink #(parameter int tab[3:2][5:7]);
  localparam int k = tab[2][6];
  initial begin
    if (tab[3][5] != 7 || tab[3][6] != 9 || tab[3][7] != 11) $stop;
    if (tab[2][5] != 5 || k != 5 || tab[2][7] != 5) $stop;
  end
endmodule
module relay #(parameter int row[0:1][2:0]);
  sink #(.tab(row)) copy();
endmodule
module t;
  localparam int base = 7;
  relay #('{'{base,base+2,base+4},'{3{5}}}) pass_through();
  initial begin
    #1;
    if (pass_through.copy.tab[2][6] != 5 || pass_through.copy.tab[3][7] != 11) $stop;
    $display("ROW_BIND_OK");
    $finish;
  end
endmodule
