// Delayed assignments between settled wires. Only logic whose inputs changed runs again, so a delayed target must
// wake its readers when its time has come.
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [7:0] count = 0, other = 0;

  // A chain: settled wire, delayed wire, settled wire, delayed part of a wire, settled wire, register.
  wire [7:0] twice = count << 1;
  wire [7:0] late;
  assign #1 late = twice;
  wire [7:0] next = late + 8'd3;
  wire [15:0] halves;
  assign #2 halves[7:0] = next;
  assign halves[15:8] = other;
  wire [15:0] sum = halves + 16'h0100;
  logic [15:0] kept = 0;
  always_ff @(posedge clk) begin
    count <= count + 1;
    if (count[1:0] == 0) other <= other + 1;
    kept <= sum;
  end

  // The source changes again before the delay is over: back to its old value, or to a third one.
  logic pulse = 0;
  wire late_pulse;
  assign #3 late_pulse = pulse;
  wire idle = !late_pulse;
  int changes = 0;
  always @(idle) changes = changes + 1;
  logic [3:0] step = 0;
  wire [3:0] late_step;
  assign #3 late_step = step;
  wire [3:0] step_out = ~late_step;

  initial begin
    #21;
    changes = 0;
    pulse = 1; #2 pulse = 0; #6;
    $display("short pulse: %b changes %0d", idle, changes);
    pulse = 1; #2 $display("early: %b", idle);
    #2 $display("in time: %b changes %0d", idle, changes);
    step = 4'd5; #2 step = 4'd9;
    #2 $display("early: %h", step_out);
    #2 $display("in time: %h", step_out);
    // Between two clock edges, as each delay ends.
    @(negedge clk);
    repeat (6) begin
      @(posedge clk);
      #1 $write("%h %h", twice, sum);
      #1 $write(" | %h %h", next, sum);
      #2 $display(" | %h %h kept %h", next, sum, kept);
    end
    $finish;
  end
endmodule
