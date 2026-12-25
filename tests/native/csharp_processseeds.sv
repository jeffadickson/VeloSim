// The initial blocks of an instance draw different random numbers, those of a generate block too.
module source;
  int unsigned a, b, c [2];
  initial a = $urandom;
  initial b = $urandom;
  for (genvar i = 0; i < 2; i++) begin : more
    initial c[i] = $urandom;
  end
endmodule

module Case;
  source one (), two ();
  int unsigned v [10];
  int same = 0;
  for (genvar i = 0; i < 10; i++) begin : draws
    initial v[i] = $urandom_range(1_000_000, 0);
  end
  initial begin
    #1;
    foreach (v[i]) for (int j = 0; j < i; j++) if (v[i] == v[j]) same++;
    if (one.a == one.b || one.a == one.c[0] || one.b == one.c[0] || one.c[0] == one.c[1]) same++;
    if (same == 0) $display("PROCESSSEEDS_OK");
    else $display("PROCESSSEEDS_BAD %0d", same);
    $finish;
  end
endmodule
