// An assertion attempt has one result however often its antecedent matches,
// and $ in a delay never runs out.
module t;
  bit clk; always #5 clk = !clk;
  int cyc, f1, p1, f2, f3, p3, f4, p4, p5;
  wire a = cyc % 4 == 1;   // cycles 1, 5, 9, ...
  wire late = cyc == 150000;
  wire start = cyc == 3;
  // One start, matches at every delay from 1 to 3. Only the first failure counts.
  // The attempts that start without a match succeed, and their pass action runs too.
  assert property (@(posedge clk) (cyc == 10) ##[1:3] 1'b1 |-> 1'b0) p1++; else f1++;
  // All three consequents hold: one pass.
  assert property (@(posedge clk) (cyc == 20) ##[1:3] 1'b1 |-> cyc < 30) p3++; else f3++;
  // a[=1] keeps matching while a is low. Every attempt fails once.
  assert property (@(posedge clk) disable iff (cyc >= 40) a[=1] |-> 1'b0) else f2++;
  // A followed-by needs one match whose consequent holds. Attempts without a match fail.
  assert property (@(posedge clk) (cyc == 10) ##[1:3] 1'b1 #-# cyc == 12) p4++; else f4++;
  // The wait lasts longer than 100000 cycles.
  assert property (@(posedge clk) start |-> ##[1:$] late) p5++; else $stop;
  always @(posedge clk) begin
    cyc <= cyc + 1;
    if (cyc == 100) begin
      if (p1 != 99 || f1 != 1 || p3 != 100 || f3 != 0 || p4 != 1 || f4 < 90) begin $display("%0d %0d %0d %0d %0d %0d", p1, f1, p3, f3, p4, f4); $stop; end
      // Attempts of cycles 0 to 37 have met a by cycle 39, except 38 and 39.
      if (f2 != 38) begin $display("f2 %0d", f2); $stop; end
      if (p5 != 99) $stop;
    end
    if (cyc == 150010) begin
      if (p5 != 150010) $stop;
      $display("ATTEMPTS_OK"); $finish;
    end
  end
endmodule
