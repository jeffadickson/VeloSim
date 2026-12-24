// A value-change process runs once at time zero, as Verilator does. An
// always @* that reads nothing never runs.
module t;
  logic [7:0] x = 3;
  int calls = 0, never = 5;
  logic q, en = 0, d = 1;
  always @(x) calls <= calls + 1;
  always @* never = 6;
  always_latch @(en or d) if (en) q = d;
  initial begin
    #1 if (calls != 1 || never != 5) $stop;
    x = 3;
    #1 if (calls != 1) $stop;
    x = 4;
    #1 if (calls != 2) $stop;
    en = 1;
    #1 en = 0;
    #1 d = 0;
    #1 if (q != 1) $stop;
    $display("FIRST_EVENT_OK");
    $finish;
  end
endmodule
