// VSIM-M10-QUAL-034. Packed aliases share storage in wildcard maps.
module t;
  int wild[*], typed[int];
  initial begin
    wild = '{"a":1, "b":2};
    typed["a"]=1;
    $display("%p %p",wild,typed);
    wild[8'h61]=3;
    $display("%p %0d %0d",wild,wild["a"],wild.size());
    wild.delete(16'h0061);
    $display("%p %0d",wild,wild.exists("a"));
    $finish;
  end
endmodule
