// A strong property counts each attempt once, also in a model with delays,
// behind a cycle delay, and on a named event. What is open at $finish fails.
module t;
  bit clk = 0, b, c;
  int cyc = 0;
  event e;
  int now_pass, now_fail, later_pass, later_fail, range_pass, until_pass, until_fail, event_pass, event_fail;
  always #1 clk = ~clk;
  assert property (@(posedge clk) s_eventually b) now_pass++; else now_fail++;
  assert property (@(posedge clk) s_eventually ##2 b) later_pass++; else later_fail++;
  assert property (@(posedge clk) s_eventually ##[2:5] b) range_pass++; else;
  assert property (@(e) c s_until b) until_pass++; else until_fail++;
  assert property (@(e) s_eventually ##1 b) event_pass++; else event_fail++;
  always @(posedge clk) begin
    cyc <= cyc + 1;
    b <= cyc == 3 || cyc == 7;
    c <= cyc != 5;
    if (cyc == 10) $finish;
  end
  always @(negedge clk) if (!cyc[0]) -> e;
  final
    if (now_pass == 9 && now_fail == 2 && later_pass == 7 && later_fail == 4 && range_pass == 7 &&
        until_pass == 3 && until_fail == 2 && event_pass == 3 && event_fail == 2) $display("STRONGDELAYS_OK");
    else $display("%0d %0d, %0d %0d %0d, %0d %0d, %0d %0d", now_pass, now_fail, later_pass, later_fail, range_pass,
                  until_pass, until_fail, event_pass, event_fail);
endmodule
