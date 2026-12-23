// VSIM-M10-QUAL-204. No receiver, variables or predicates.
// Empty tuples must not change existing storage or the caller's stream.
module t;
  int x;
  int ok;
  process p;
  string before_state;
  initial begin
    x=93;
    p=process::self();
    before_state=p.get_randstate();
    ok=std::randomize();
    std::randomize();
    if (ok!=1 || x!=93 || p.get_randstate()!=before_state) $stop;
    $display("EMPTY_SCOPE_OK");
    $finish;
  end
endmodule
