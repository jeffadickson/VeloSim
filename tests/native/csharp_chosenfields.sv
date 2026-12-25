// Records in a vector, of which one is chosen at run time, copied side by side or cut off by a cast, are kept field by
// field. Whatever reads or writes one whole must see the same value, and a number without an element reads 0.
package chosen;
  typedef struct packed {logic [7:0] id; logic [63:0] data; logic [1:0] resp; logic last;} beat_t;
  typedef struct packed {logic [3:0] way; beat_t beat;} tagged_t;
  typedef struct packed {beat_t r; logic r_valid; logic [9:0] b; logic b_valid; logic ready;} reply_t;
endpackage

module leaf import chosen::*; #(parameter int K = 0)
    (input logic clk, input logic [63:0] seed, input tagged_t shared, output reply_t out);
  logic [7:0] count = 8'(K);
  always_ff @(posedge clk) count <= count + 8'(seed[3:0]) + 1;
  beat_t low;
  assign low = beat_t'(shared); // leaves out the way
  assign out.r = count[1] ? low : '{id: count, data: seed ^ {8{count}}, resp: count[3:2], last: count[0]};
  assign out.r_valid = count[2] ^ seed[K];
  assign out.b = {count, seed[K+:2]};
  assign out.b_valid = &count[1:0];
  assign out.ready = |count[3:0];
endmodule

module switch import chosen::*; #(parameter int N = 5)
    (input reply_t [N-1:0] in, input logic [2:0] r_from, b_from, whole_from, output reply_t out, output reply_t whole, output logic [N-1:0] valid);
  always_comb begin
    out         = '0;
    out.r       = in[r_from].r;
    out.r_valid = in[r_from].r_valid;
    if (in[b_from].b_valid) begin
      out.b       = in[b_from].b;
      out.b_valid = 1'b1;
    end
    for (int i = 0; i < N; i++) if (in[i].ready && r_from != 3'(i)) out.ready = 1'b1;
  end
  assign whole = in[whole_from];
  for (genvar i = 0; i < N; i++) assign valid[i] = in[i].r_valid;
endmodule

module chosenfields;
  import chosen::*;
  bit clk;
  logic [31:0] cycle = 0;
  logic [63:0] seed = 64'h9e3779b97f4a7c15;
  logic [159:0] sum = '0;
  tagged_t source;
  tagged_t [4:0] copies;
  reply_t [4:0] replies;
  reply_t [0:4] turned;
  reply_t one, all, back;
  logic [4:0] valid;
  logic signed [71:0] small_signed;
  logic [99:0] stretched, padded;
  logic [3:0][63:0] numbers;
  logic [63:0] number;
  beat_t [2:0] window;

  always #1 clk = ~clk;
  assign source = '{way: seed[3:0], beat: '{id: seed[20:13], data: seed * 3, resp: seed[31:30], last: seed[7]}};
  assign copies = {5{source}};
  for (genvar i = 0; i < 5; i++) leaf #(.K(i)) l (.clk, .seed, .shared(copies[i]), .out(replies[i]));
  switch s (.in(replies), .r_from(seed[10:8]), .b_from(seed[13:11]), .whole_from(seed[16:14]), .out(one), .whole(all), .valid);
  always_comb for (int i = 0; i < 5; i++) turned[i] = replies[i];
  assign back = turned[seed[18:17]];
  assign small_signed = {replies[1].r.data, replies[2].r.id};
  assign stretched = 100'(small_signed); // extends the sign
  assign padded = 100'(replies[3].r);
  assign numbers = {replies[0].r.data, replies[1].r.data, replies[2].r.data, seed};
  assign number = numbers[seed[20:19]];
  always_comb begin
    window = {3{replies[seed[23:22]].r}};
    window[1].data[15:8] = 8'h5a;
    if (seed[40]) window[seed[24]].resp = 2'b10;
  end

  always_ff @(posedge clk) begin
    cycle <= cycle + 1;
    seed  <= {seed[62:0], seed[63] ^ seed[61] ^ seed[60] ^ seed[4]};
    sum   <= {sum[152:0], sum[159:153]} ^ (seed[10:8] < 5 && seed[13:11] < 5 ? 160'(one) : '0) ^ (seed[16:14] < 5 ? {160'(all) << 3} : '0) ^ {160'(back) << 11} ^ 160'(stretched) ^ {160'(padded) << 50} ^
             160'(number) ^ 160'(valid) ^ 160'(window[0]) ^ {160'(window[1]) << 7} ^ {160'(window[2]) << 70} ^ 160'(copies[seed[1:0]].beat.id);
`ifndef VERILATOR // It reads something else there, which is legal too.
    if (seed[16:14] > 4 && all !== '0) $display("no element %0d, but %h", seed[16:14], all);
    if (seed[10:8] > 4 && one.r !== '0) $display("no element %0d, but %h", seed[10:8], one.r);
`endif
    if (cycle == 500) begin
      $display("CHOSENFIELDS %h", sum);
      $finish;
    end
  end
endmodule
