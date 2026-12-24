// A statement that sets several variables may be split where it closes a loop. One that also
// prints, calls a task with side effects, or reports unique and priority
// violations must still do so exactly once per change.
module t;
  logic [3:0] sel = 0;
  logic run = 0;
  logic a1, b1, back1, a2, b2, back2, a3, b3, back3, a4, b4, back4;
  logic [3:0] noted = 0;
  assign back1 = a1 ^ run;
  assign back2 = a2 ^ run;
  assign back3 = a3 ^ run;
  assign back4 = a4 ^ run;
  task automatic note(input logic v, output logic q);
    noted = sel;
    $display("note %0d", sel);
    q = v;
  endtask
  // Two items match the last value, which has to be reported once.
  always @(sel or back1) begin
    unique case (1'b1)
      sel == 4 || sel[3]: begin a1 = sel[2]; b1 = back1; end
      sel == 15, sel[3:1] == 1: begin a1 = 1'b1; b1 = ~back1; end
      default: begin a1 = 1'b0; b1 = 1'b0; end
    endcase
  end
  always @(sel or back2)
    priority if (sel[1:0] == 0) begin a2 = sel[3]; b2 = back2; end
    else if (sel[1:0] != 2) begin a2 = 1'b1; b2 = sel[2]; end
    else if (sel[1]) a2 = 1'b0;
  always @(sel or back3)
    if (sel[0]) begin a3 = sel[1]; b3 = back3; $display("three %0d", sel); end
    else begin a3 = 1'b0; b3 = sel[3]; end
  always @(sel or back4)
    case (sel[1:0])
      2'd1: begin note(sel[2], a4); b4 = back4; end
      default: begin a4 = sel[0]; b4 = ~sel[1]; end
    endcase
  initial begin
    for (int i = 1; i < 15; i++) begin
      #10 sel = 4'(i);
      #1 $display("%0d: %b%b %b%b %b%b %b%b %0d", i, a1, b1, a2, b2, a3, b3, a4, b4, noted);
    end
    $display("KEEPS_OK");
    #10 sel = 15;
    #1 $finish;
  end
endmodule
