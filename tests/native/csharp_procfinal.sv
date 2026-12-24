// VSIM-M10-QUAL-198. Never leak the last initial's handle into final.
module t;
  process p;
  initial begin
    p=process::self();
    $finish;
  end
  final begin
    p=process::self();
  end
endmodule
