// VSIM-M10-QUAL-198. Resumable process identity is outside this subset.
module t;
  process p;
  initial begin
    #2;
    p=process::self();
    $finish;
  end
endmodule
