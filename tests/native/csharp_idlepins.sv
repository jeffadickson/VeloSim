// A host that drives the inputs: some are read only by clocked processes, directly or through logic that only they read.
module t(input logic c0, slow, rst, en, input logic [7:0] t0, c, output logic [7:0] observed, input logic [79:0] wide, input logic [3:0] at,
         output logic [7:0] q, output logic [31:0] sum, output logic [79:0] last);
  logic [7:0] next, mem [0:15], old; logic [31:0] add; logic [11:0] count = 0;
  logic [7:0] held; logic [31:0] total; logic [79:0] seen;
  assign observed = c + 8'd1;
  assign q = held, sum = total, last = seen;
  assign next = t0 ^ {at, ~at};
  assign add = total + 32'(wide[40:20]);
  always_ff @(posedge c0) held <= t0;
  always_ff @(posedge c0 or posedge rst) if (rst) total <= 32'h1; else if (en) total <= add;
  always_ff @(posedge c0) if (en) mem[at] <= next;
  always_ff @(negedge slow) begin seen <= wide ^ 80'(old); old <= mem[at]; end
  always_ff @(posedge c0) if (at == 4'd9) count <= count + 1;
  always_ff @(posedge slow) if (count == 700) begin $display("IDLE_PINS %h %h %h %h", q, sum, last, old); $finish; end
endmodule
