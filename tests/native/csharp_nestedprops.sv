// Property operators inside other ones (IEEE 1800-2023 16.12), counted by assertions and by hand from the history.
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  int cyc = 0;
  logic a, b;
  wire [31:0] pattern_a = 32'b0110_1001_1100_0101_1011_0010_1110_0110;
  wire [31:0] pattern_b = 32'b1010_0110_0101_1100_0111_1001_0010_1101;
  assign a = pattern_a[cyc % 32];
  assign b = pattern_b[cyc % 32];
  int fails[6], wants[6];
  logic a1 = 0, b1 = 0;

  assert property (@(posedge clk) a implies nexttime b) else fails[0]++;
  assert property (@(posedge clk) (nexttime a) implies (nexttime b)) else fails[1]++;
  assert property (@(posedge clk) (nexttime a) iff (nexttime b)) else fails[2]++;
  assert property (@(posedge clk) (a s_until b) implies (a s_until b)) else fails[3]++;
  assert property (@(posedge clk) not (a and nexttime b)) else fails[4]++;
  assert property (@(posedge clk) if (a) nexttime b else nexttime a) else fails[5]++;

  always @(posedge clk) begin
    if (cyc > 0) begin
      wants[0] += int'(a1 && !b);
      wants[1] += int'(a && !b);
      wants[2] += int'(a != b);
      wants[4] += int'(a1 && b);
      wants[5] += int'(a1 ? !b : !a);
    end
    a1 <= a;
    b1 <= b;
    cyc <= cyc + 1;
  end

  initial begin
    repeat (60) @(posedge clk);
    #1;
    foreach (fails[i])
      if (fails[i] != wants[i]) begin
        $display("assertion %0d failed %0d times, not %0d", i, fails[i], wants[i]);
        $stop;
      end
    if (wants[0] == 0 || wants[4] == 0) $stop;
    $display("NESTED_PROPERTIES_OK");
    $finish;
  end
endmodule
