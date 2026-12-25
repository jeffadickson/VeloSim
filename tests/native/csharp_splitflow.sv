// Always blocks that both feed other logic and read its results in other branches. By variable none of
// them is a loop, so each is divided by which statements depend on each other. These have the parts
// that make that hard: local variables, loops, arrays, functions, records and values used twice.
// The checksum is what every simulator must get.
typedef struct packed { logic [7:0] data; logic [3:0][1:0] tag; logic valid; } word_t;
module twist(input logic [15:0] a, b, output logic [15:0] x, y);
  assign x = (a + b) ^ {b[7:0], b[15:8]};
  assign y = {a[2:0], a[15:3]} - b;
endmodule
module dut(input logic clk, input logic [31:0] v, output logic [31:0] out);
  logic [15:0] state [0:3], state_new [0:3];
  logic [1:0] step;
  logic [15:0] qa, qb, qx, qy;
  logic we;
  initial begin step = 0; for (int i = 0; i < 4; i++) state[i] = 16'(i); end
  twist q(.a(qa), .b(qb), .x(qx), .y(qy));
  // The state machine: what goes to the shared unit, and where its results go.
  always @* begin : flow
    integer i;
    for (i = 0; i < 4; i = i + 1) state_new[i] = 16'h0;
    we = 0;
    qa = 0;
    qb = 0;
    if (v[31]) begin
      for (i = 0; i < 4; i = i + 1) state_new[i] = v[15:0] + state[i];
      we = 1;
    end
    if (v[30]) begin
      we = 1;
      case (step)
        2'd0: begin qa = state[0]; qb = state[1]; state_new[0] = qx; state_new[1] = qy; end
        2'd1: begin qa = state[2]; qb = state[3]; state_new[2] = qx; state_new[3] = qy; end
        2'd2: begin qa = state[0]; qb = state[3]; {state_new[0], state_new[3]} = {qy, qx}; end
        default: begin end
      endcase
    end
  end
  always_ff @(posedge clk) begin
    if (we) for (int i = 0; i < 4; i++) state[i] <= state_new[i];
    step <= step + 1;
  end
  // Local variables that two results need, and a function that reads a signal of the module.
  logic [7:0] near, far, middle, gain;
  function automatic logic [7:0] scaled(input logic [7:0] x);
    logic [7:0] t;
    t = x * gain;
    return t ^ {4'b0, x[7:4]};
  endfunction
  assign middle = scaled(near) + 8'd3;
  assign gain = v[7:0] | 8'd1;
  always_comb begin
    logic [7:0] base, extra;
    base = v[15:8] ^ v[23:16];
    extra = '0;
    for (int k = 0; k < 4; k++) if (v[k]) extra[k +: 2] = extra[k +: 2] + 2'd1;
    if (v[4]) begin
      near = base + extra;
      far = middle - extra;
    end else begin
      near = ~base;
      far = scaled(middle) ^ base;
    end
  end
  // A result that the block itself uses again, before and after it changes.
  logic [7:0] first, second, third, back;
  assign back = first ^ 8'h3c;
  always_comb begin
    first = v[7:0];
    if (v[8]) first = first + 8'd7;
    second = first ^ 8'h55;
    third = back + 8'd1;
    if (v[9]) third[3:0] = back[7:4];
  end
  // Fields of a record at positions known only while running.
  word_t [1:0] in, kept;
  logic [1:0] tag, chosen;
  logic taken;
  assign in = {v[16:0], v[31:15]};
  assign chosen = tag + 2'd1;
  always_comb begin
    tag = '0;
    taken = 1'b0;
    unique case (v[1:0])
      2'd0, 2'd1: begin tag = in[v[2]].tag[v[4:3]]; taken = in[0].valid; end
      2'd2: begin tag = in[1].tag[2]; taken = chosen[0]; end
      default: taken = ^chosen;
    endcase
    kept = in;
    kept[v[5]].tag[chosen] = 2'b10;
  end
  // Three results, each following from logic behind the one before.
  logic [3:0] s1, s2, s3, r1, r2;
  assign r1 = s1 + 4'd3;
  assign r2 = s2 ^ r1;
  always_comb
    if (v[12]) begin s1 = v[3:0]; s2 = r1; s3 = r2; end
    else if (v[13]) begin s1 = v[7:4]; s2 = ~r1; s3 = r2 + 4'd1; end
    else begin s1 = '0; s2 = v[11:8]; s3 = r1; end
  // A latch keeps its value in either copy.
  logic [7:0] held, open, through;
  assign through = open + 8'd9;
  always_latch if (v[14]) begin open = v[31:24]; held = through; end
  assign out = {state[0] ^ state[1], state[2] ^ state[3]} ^ {near, far, first, second} ^ {third, s1, s2, s3, r2, 8'b0} ^
               {held, open, kept[1][15:0]} ^ {kept[0], 13'b0, tag} ^ {31'b0, taken};
endmodule
module t;
  logic clk = 0;
  logic [31:0] v = 32'h1234_5678, out, sum = 32'h811c_9dc5;
  dut d(.*);
  initial begin
    for (int n = 0; n < 3000; n++) begin
      #5 clk = 1;
      #5 clk = 0;
      #1 sum = (sum ^ out) * 32'h0100_0193;
      v = {v[30:0], v[31] ^ v[21] ^ v[1] ^ v[0]} + 32'(n);
    end
    $display("SPLITFLOW %h", sum);
    $finish;
  end
endmodule
