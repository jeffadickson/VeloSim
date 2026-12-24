// Generated with --settle-reads: an initial process sees the logic that follows from its writes.
module inverter(input logic [3:0] a, output logic [3:0] y);
  assign y = ~a;
endmodule

// The port copies a variable that the block writes, so a read of the port reads the variable.
module selector(input logic sel, output logic val);
  logic kept;
  always_comb begin
    kept = 0;
    if (sel) kept = 1;
  end
  assign val = kept;
endmodule

module t;
  logic [3:0] a;
  logic en;
  wire [3:0] y;
  logic [3:0] masked;
  int changes = 0;
  int total;
  inverter u(.a(a), .y(y));
  logic pick, picked;
  selector s(.sel(pick), .val(picked));
  always_comb masked = en ? y : 4'd0;
  always @(masked) changes = changes + 1;
  task set(input logic [3:0] v);
    a = v;
  endtask
  initial begin
    en = 1;
    a = 4'd3;
    if (masked != 4'd12) $stop;
    set(4'd5);
    if (y != 4'd10 || masked != 4'd10) $stop;
    total = 0;
    for (int i = 0; i < 4; i++) begin
      a = i[3:0];
      total += masked;
    end
    pick = 0;
    if (picked) $stop;
    pick = 1;
    if (!picked) $stop;
    pick = 0;
    if (picked) $stop;
    if (total != 15 + 14 + 13 + 12) $stop;
    #1 en = 0;
    if (masked != 0) $stop;
    en = 1;
    changes = 0;
    #1;
    // A value that came and went inside one step is no event.
    if (changes != 0 || masked != 4'd12) $stop;
    $display("SETTLE_READS_OK");
    $finish;
  end
endmodule
