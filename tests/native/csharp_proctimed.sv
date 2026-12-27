// VSIM-M10-QUAL-198. A process keeps its identity while it waits, without other blocks that need processes.
module t;
  process p, q;
  initial begin
    q=process::self();
    #2;
    p=process::self();
    $display("%b %b %0d %s", p!=null, p==q, $time, p.status().name());
    $finish;
  end
endmodule
