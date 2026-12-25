// A record of many one-bit fields that several places use whole stays one vector, as does its register. One that is only
// handed on is split into its fields. Either way every field and every whole value must be right.
package packets;
  typedef struct packed {
    logic [31:0] target; logic valid, taken, call, ret, way, bank, error, hit; logic [11:0] index; logic [7:0] tag;
    logic start, stop, miss; logic [35:0] rest;
  } packet_t; // 99 bits in 14 fields
endpackage

module flop import packets::*; (input logic clk, input packet_t din, output packet_t dout);
  packet_t held = '0;
  always_ff @(posedge clk) held <= din;
  assign dout = held;
endmodule

module maker import packets::*; #(parameter int K = 0) (input logic [63:0] seed, output packet_t p);
  assign p.target = seed[31:0] ^ 32'(K);
  assign p.valid = seed[K];
  assign p.taken = seed[K+1] & seed[9];
  assign p.call = ^seed[K+:5];
  assign p.ret = seed[K+3];
  assign p.way = seed[K+4] | seed[20];
  assign p.bank = seed[K+5];
  assign p.error = &seed[K+:3];
  assign p.hit = seed[K+7];
  assign p.index = seed[40:29];
  assign p.tag = seed[50:43] + 8'(K);
  assign p.start = seed[K+8];
  assign p.stop = ~seed[K+9];
  assign p.miss = seed[K+10];
  assign p.rest = seed[63:28];
endmodule

module smallfields;
  import packets::*;
  bit clk;
  logic [31:0] cycle = 0;
  logic [63:0] seed = 64'h9e3779b97f4a7c15;
  logic [98:0] sum = '0;
  packet_t busy, busy_q, other, other_q, passed, first, second;

  always #1 clk = ~clk;
  maker #(1) make_busy (.seed, .p(busy));
  maker #(2) make_other (.seed(~seed), .p(other));
  maker #(3) make_passed (.seed({seed[31:0], seed[63:32]}), .p(passed));
  flop f0 (.clk, .din(busy), .dout(busy_q));
  flop f1 (.clk, .din(other), .dout(other_q));
  assign first  = seed[5] ? busy_q : seed[6] ? other_q : busy;
  assign second = seed[7] ? busy_q : seed[8] ? busy : other_q;

  always_ff @(posedge clk) begin
    cycle <= cycle + 1;
    seed  <= {seed[62:0], seed[63] ^ seed[61] ^ seed[60] ^ seed[4]};
    sum   <= {sum[90:0], sum[98:91]} ^ first ^ {second[49:0], second[98:50]} ^ 99'({passed.valid, passed.taken, passed.tag, passed.miss, passed.rest}) ^
             99'({busy_q.valid, busy_q.hit, busy_q.index});
    if (cycle == 500) begin
      $display("SMALLFIELDS %h", sum);
      $finish;
    end
  end
endmodule
