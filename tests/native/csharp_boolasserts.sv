// Properties made of Booleans at one or two clock ticks need no list of open attempts. All of them count what
// they do here, next to the same rule written as a sequence that takes the general path.
module t;
  logic clk = 0, a = 0, b = 0, c = 0, off = 0, stop = 0;
  int unsigned r = 32'h1234_5678;
  int fail[12], pass[12];
  default clocking @(posedge clk); endclocking
  p0: assert property (a |-> b) pass[0]++; else fail[0]++;
  p1: assert property (a |=> b) pass[1]++; else fail[1]++;
  p2: assert property (a || b) pass[2]++; else fail[2]++;
  p3: assert property (disable iff (off) a |=> b) pass[3]++; else fail[3]++;
  p4: assert property (disable iff (off) a |-> b) pass[4]++; else fail[4]++;
  p5: assert property (accept_on(stop) a |=> b) pass[5]++; else fail[5]++;
  p6: assert property (reject_on(stop) a |=> b) pass[6]++; else fail[6]++;
  p7: assert property (a |=> b == $past(c)) pass[7]++; else fail[7]++;
  p8: assert property (a |-> (b |-> c)) pass[8]++; else fail[8]++;
  p9: assert property (not (a && b)) pass[9]++; else fail[9]++;
  // The same as p1 and p3, through two steps.
  p10: assert property (a |-> ##1 b) pass[10]++; else fail[10]++;
  p11: assert property (disable iff (off) a |-> ##1 b) pass[11]++; else fail[11]++;
  initial begin
    for (int n = 0; n < 2000; n++) begin
      #5 clk = 1;
      #5 clk = 0;
      r = {r[30:0], r[31] ^ r[21] ^ r[1] ^ r[0]};
      a = r[0]; b = r[3] | r[7]; c = r[5]; off = &r[12:10]; stop = &r[17:15];
      if (n == 700) $assertoff(0, t);
      if (n == 760) $asserton(0, t);
      if (n == 900) $assertkill(0, t);
      if (n == 950) $asserton(0, t);
    end
    for (int i = 0; i < 12; i++) $display("%0d: %0d %0d", i, pass[i], fail[i]);
    $finish;
  end
endmodule
