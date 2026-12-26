// A clocked process that schedules its stores to wide memory and reads it wakes nobody before the commit. One that also
// writes a variable at once wakes only the readers of that. A process that calls C code and then waits wakes nearly nothing.
module t;
  import "DPI-C" function int abs(input int n);
  logic clk = 0, busy = 1; logic [2:0] a = 0; logic [3:0] we = 0; logic [127:0] d = 0;
  logic [127:0] ram[8], old, seen; logic [127:0] other[8], mixed; logic [7:0] now = 0, twice; int cyc = 0, limit;
  initial for (int i = 0; i < 8; i++) begin ram[i] = 128'(i); other[i] = 0; end
  always @(posedge clk) begin
    for (int i = 0; i < 4; i++) if (we[i]) ram[a][i*32+:32] <= d[i*32+:32];
    old <= ram[a];
    assert (limit != 5); // Counting it wakes nobody
  end
  assign seen = ram[a] ^ {old[63:0], old[127:64]};
  // The variable changes at once and its reader follows in the same step, but the memory waits for the commit.
  always @(negedge clk) begin
    now = now + 8'(a) + 1;
    other[a] <= {4{d[31:0] ^ 32'(now)}};
  end
  assign twice = now * 2;
  assign mixed = other[a] + other[3'(a + 1)] + 128'(twice);
  always @(negedge clk) begin
    cyc <= cyc + 1; a <= a * 3 + 1 + cyc[4:2]; we <= we * 5 + 3; d <= {d[95:0], d[31:0] * 32'd1664525 + 32'd1013904223};
    if (cyc > 90) busy <= 0;
  end
  always #5 clk = ~clk;
  always @(posedge clk) #1 $display("%0d %h %h %h %h", cyc, old, seen, mixed, twice);
  initial begin
    limit = abs(-1234);
    #2 while (busy) #10;
    we = 4'hf; a = 2; // Its own changes still reach everything
    #1 $display("end %0d %h %h", limit, seen, mixed);
    #20 $display("end %h %h", seen, mixed);
    $finish;
  end
endmodule
