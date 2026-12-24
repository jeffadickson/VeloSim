// VSIM-M10-QUAL-035. One model owns the static queue, one call owns the other.
module t;
  function automatic int sizes();
    static int kept[$];
    int fresh[$];
    kept.push_back(2);
    fresh.push_back(4);
    return kept.size()*10+fresh.size();
  endfunction
  initial begin
    repeat (3) $display("%0d", sizes());
    $finish;
  end
endmodule
