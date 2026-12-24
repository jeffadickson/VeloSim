module t;
  // Independent oracle: each bit of a mask selects one distinct key.
  int a[int], b[int];
  int i, j, k, checks;
  initial begin
    checks=0;
    for (i=0; i<16; i++) begin
      for (j=0; j<16; j++) begin
        a.delete(); b.delete();
        for (k=0; k<4; k++) begin
          if (i[k]) a[k-2]=k+1;
          if (j[3-k]) b[1-k]=4-k;
        end
        if ((a==b)!=(i==j) || (a!=b)!=(i!=j)) $stop;
        if ((a===b)!=(i==j) || (a!==b)!=(i!=j)) $stop;
        checks++;
      end
    end
    $display("checked %0d pairs",checks);
    $finish;
  end
endmodule
