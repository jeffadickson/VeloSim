// Pattern initializers of fixed arrays that live in a block or a task run at
// every activation. An unsized decimal keeps all of its bits.
module t;
  logic [128:0] wide = 442093479423423857275364882039482723489;
  function automatic int sum(int n);
    int part[3] = '{n, n + 1, n + 2};
    int same[3] = '{3{n}};
    sum = part[0] + part[1] + part[2] + 100 * (same[0] + same[1] + same[2]);
    part[0] = 99;
    same[1] = 99;
  endfunction
  initial begin
    automatic int ones[4] = '{4{1}};
    if (ones[0] != 1 || ones[3] != 1) $stop;
    for (int i = 0; i < 2; i++) begin
      automatic int pair[2] = '{2{i}};
      if (pair[0] != i || pair[1] != i) $stop;
      pair[0] = 77;
    end
    if (sum(1) != 306 || sum(5) != 1518) $stop;
    if (wide != 129'h1_4c981b65_ec9f1518_056baf83_5155aca1) $stop;
    $display("ARRAY_LOCALS_OK");
    $finish;
  end
endmodule
