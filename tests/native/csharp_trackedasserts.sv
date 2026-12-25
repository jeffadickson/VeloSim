// Properties whose attempts are each at one place at a time are followed as bits of a word. The counts are those from
// when every attempt had a list of threads, plus a success for each attempt whose left side did not match. Only in p20 the
// list missed a disable condition during the antecedent.
module t;
  logic clk = 0, a = 0, b = 0, c = 0, off = 0;
  int unsigned r = 32'h1234_5678;
  int fail[21], pass[21], seen = 0;
  default clocking @(posedge clk); endclocking
  p0: assert property (a |-> ##1 b) pass[0]++; else fail[0]++;
  p1: assert property (a |=> ##2 b) pass[1]++; else fail[1]++;
  p2: assert property (a |-> ##[1:3] b) pass[2]++; else fail[2]++;
  p3: assert property (a |-> ##[0:2] b) pass[3]++; else fail[3]++;
  p4: assert property (a |-> b ##1 c) pass[4]++; else fail[4]++;
  p5: assert property (a |-> b[*2] ##1 c) pass[5]++; else fail[5]++;
  p6: assert property (a |-> ##1 b[*3]) pass[6]++; else fail[6]++;
  p7: assert property (a ##1 b |-> c) pass[7]++; else fail[7]++;
  p8: assert property (a ##1 b |=> c ##[1:4] a) pass[8]++; else fail[8]++;
  p9: assert property (a[*2] |-> ##1 b) pass[9]++; else fail[9]++;
  p10: assert property (a |-> ##[2:$] b) pass[10]++; else fail[10]++;
  p11: assert property (a |-> b ##[1:$] c) pass[11]++; else fail[11]++;
  p12: assert property (disable iff (off) a |-> ##[1:3] b) pass[12]++; else fail[12]++;
  p13: assert property (disable iff (off) a |-> ##[1:$] b) pass[13]++; else fail[13]++;
  p14: assert property (a ##1 b) pass[14]++; else fail[14]++;
  p15: assert property (not (a ##2 b)) pass[15]++; else fail[15]++;
  p16: assert property (a |-> ##59 b) pass[16]++; else fail[16]++;
  p17: assert property (a |-> ##70 b) pass[17]++; else fail[17]++;  // Too long for one word
  p18: assert property (a |-> (b ##0 c) ##1 $past(a, 2)) pass[18]++; else fail[18]++;
  p19: assert property (@(negedge clk) disable iff (off) a |-> ##2 b) pass[19]++; else fail[19]++;
  p20: assert property (disable iff (off) a ##3 b |-> c) pass[20]++; else fail[20]++;
  c0: cover property (a ##1 b ##2 c) seen++;
  initial begin
    for (int n = 0; n < 2000; n++) begin
      #5 clk = 1;
      #5 clk = 0;
      r = {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
      a = r[0]; b = r[3] & r[8]; c = r[5]; off = &r[13:10];
      if (n == 700) $assertoff(0, t);
      if (n == 760) $asserton(0, t);
      if (n == 900) $assertkill(0, t);
      if (n == 950) $asserton(0, t);
    end
    for (int i = 0; i < 21; i++) $display("%0d: %0d %0d", i, pass[i], fail[i]);
    $display("%0d", seen);
    $finish;
  end
endmodule
