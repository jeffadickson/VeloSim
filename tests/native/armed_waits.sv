module t;
  bit line, parent, child;
  task automatic mark();
    if (!parent) $stop;
    child=1;
  endtask
  initial begin
    fork
      mark();
      begin do if (!parent) $stop; while (0); end
    join_none
    if (child) $stop;
    parent=1;
    #2;
    if (!child) $stop;
  end
  int readbacks, ack;
  initial #1 begin
    line=1;
    @(line);
    if (line || ack!=7) $stop;
    readbacks++;
  end
  initial @(posedge line) begin
    line=0;
    ack=7;
    @(edge line);
    $stop;
  end
  initial begin
    #4;
    if (readbacks!=1 || ack!=7 || !child) $stop;
    $display("observed %0d %0d",readbacks,ack);
    $finish;
  end
endmodule
