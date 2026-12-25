// A block with a false loop is divided after wires that it reads have become part of it. One wire is read by two of its parts.
module source(input logic clk, input logic [31:0] seed, output logic [31:0] data, output logic valid, output logic [1:0] kind);
  logic [31:0] state;
  assign data = {state[15:0], state[31:16]};
  assign kind = state[4:3] ^ 2'b01;
  always_ff @(posedge clk) begin
    state <= seed;
    valid <= seed[0];
  end
endmodule

module control(input logic clk, input logic reset, input logic [31:0] data, input logic valid, input logic [1:0] kind, input logic [9:0] request,
               output logic [9:0] packet, output logic [31:0] result, output logic [2:0] next);
  logic write, posted;
  logic [2:0] state;
  assign write = packet[9];
  assign posted = packet[8];
  always_comb begin
    next = state;
    packet = 0;
    result = 0;
    case (state)
      0: if (valid) next = 1;
      1: begin
        packet = request;
        if (write & posted) next = 2;
        else if (write) next = 3;
        else next = 4;
      end
      2: begin
        packet = {2'b01, data[7:0]};
        next = posted ? 3 : 0;
      end
      3: begin
        result = {30'd0, kind} + 7;
        next = 4;
      end
      default: if (valid) begin
        result = data;
        next = 0;
      end
    endcase
  end
  always_ff @(posedge clk) if (reset) state <= 0; else state <= next;
endmodule

module top;
  logic clk = 0, reset = 1, valid;
  logic [31:0] seed = 32'h12345679, data, result, sum = 0;
  logic [9:0] request, packet;
  logic [2:0] next;
  logic [1:0] kind;
  always #5 clk = ~clk;
  assign request = seed[20:11];
  source s(.clk, .seed, .data(data[31:0]), .valid, .kind);
  control c(.clk, .reset, .data, .valid, .kind, .request, .packet, .result, .next);
  always @(posedge clk) begin
    seed <= {seed[30:0], seed[31] ^ seed[21] ^ seed[1] ^ seed[0]};
    sum <= {sum[30:0], sum[31]} ^ result ^ {packet, 19'd0, next};
  end
  initial begin
    #12 reset = 0;
    #4000;
    $display("SPLITFOLD %h", sum);
    $finish;
  end
endmodule
