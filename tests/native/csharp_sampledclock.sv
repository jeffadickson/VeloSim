// An assertion clocked by a variable of the design samples what stood before the variable changed.
module t(input logic clk);
  int cyc = 0, twice = 0;
  int good = 0, bad = 0, disabled = 0, past = 0, strong_pass = 0;

  always_ff @(posedge clk) begin
    cyc <= cyc + 1;
    twice <= 2 * (cyc + 1);
  end

  // The sampled values belong to one clock: `twice` never runs ahead of `cyc`.
  assert property (@(cyc) twice == 2 * cyc) good++; else bad++;
  // The disable condition itself sees current values.
  assert property (@(cyc) disable iff (cyc != $sampled(cyc)) 0) disabled++; else disabled++;
  assert property (@(cyc) cyc < 2 || $past(cyc) == cyc - 1) past++; else bad++;
  // The first change is the only one that samples 0.
  assert property (@(cyc) s_eventually (cyc == 0)) strong_pass++; else;
  assert property (@(cyc) cyc < 5) else if (cyc != 6 && cyc != 7) bad++;

  always_ff @(posedge clk)
    if (cyc == 7) begin
      if (good != 6 && good != 7) $display("good %0d", good);
      if (past != good || bad != 0 || disabled != 0) $display("past %0d bad %0d disabled %0d", past, bad, disabled);
      if (strong_pass != 1) $display("strong %0d", strong_pass);
      $display("SAMPLEDCLOCK_OK");
      $finish;
    end
endmodule
