// VSIM-M10-QUAL-199. Independent process-state checks on both call forms.
module t;
  process p;
  int seed;
  int first;
  int second;
  int third;
  int result;
  initial begin
    p=process::self();
    p.srandom(203);
    first=$urandom();
    second=$urandom();
    third=$urandom();
    seed=203;
    result=$random(seed);
    if (seed!=first || result!=second || $urandom()!=third) $stop;
    seed=203;
    $random(seed);
    if (seed!=first || $urandom()!=third) $stop;
    seed=203;
    $urandom(seed);
    if (seed!=203 || $urandom()!=second) $stop;
    p.srandom(203);
    $random;
    if ($random!=second) $stop;
    $display("SEEDED_OK");
    $finish;
  end
endmodule
