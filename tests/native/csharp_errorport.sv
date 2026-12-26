// Each master of a crossbar picks its answer from the slaves by number. The slaves' fields stand side by side in the
// model, so one load reads the chosen one. The last place is an answer of the master's own, for an address that no
// slave takes. Every reader has to see the right one, also a reader with the slaves in another order, a small one,
// and one whose number has no place at all.
package answers;
  typedef struct packed {logic [6:0] id; logic [63:0] data; logic [2:0] resp; logic last; logic valid;} answer_t;
endpackage

module slave import answers::*; #(parameter int K = 0) (input logic clk, input logic [63:0] seed, output answer_t [2:0] out);
  logic [31:0] state = 32'(K) * 32'h01234567;
  always_ff @(posedge clk) if (seed[K]) state <= {state[30:0], state[31]} + seed[K+:32];
  always_comb
    for (int m = 0; m < 3; m++) begin
      out[m] = '{id: 7'(state >> (m + 3)), data: {~state, state}, resp: state[m+:3], last: seed[m + K + 9] & state[4], valid: ^state[m+:9]};
      if (state[m]) out[m].data = {state, state} ^ {8{8'(m * 29 + K)}};
      else if (out[m].last) out[m].id = out[m].id + 1;
    end
endmodule

module master import answers::*; #(parameter int N = 8, parameter int K = 0)
    (input logic clk, input logic [63:0] seed, input answer_t [N-1:0] from, input logic [3:0] number, output answer_t one, output logic [63:0] kept);
  answer_t mistake;
  logic [6:0] wrong = 7'(K);
  always_ff @(posedge clk) begin
    if (int'(number) == N) wrong <= wrong + 3;
    if (one.valid) kept <= kept ^ one.data; // Only a clocked block reads this field
  end
  assign mistake = '{id: wrong, data: 64'hbad0_0000 + 64'(wrong), resp: 3'd3, last: 1'b1, valid: seed[K]};
  answer_t [N:0] all;
  assign all = {mistake, from};
  assign one = all[number];
  initial kept = 0;
endmodule

module errorport;
  import answers::*;
  bit clk;
  logic [31:0] cycle = 0;
  logic [63:0] seed = 64'hd1b54a32d192ed03;
  logic [255:0] sum = '0;
  answer_t [7:0][2:0] out;
  answer_t [2:0][7:0] in, turned;
  answer_t [3:0] few;
  answer_t [2:0] one, other;
  answer_t fewer, plain;
  logic [2:0][63:0] kept, others;
  logic [63:0] left;
  logic [3:0] number;

  always #1 clk = ~clk;
  for (genvar s = 0; s < 8; s++) begin : slaves
    slave #(.K(s)) i (.clk, .seed, .out(out[s]));
    for (genvar m = 0; m < 3; m++) begin : ways
      assign in[m][s] = out[s][m];
      assign turned[m][7-s] = out[s][m];
    end
  end
  assign number = seed[3:0] % 9;
  for (genvar m = 0; m < 3; m++) begin : masters
    master #(.K(m)) i (.clk, .seed, .from(in[m]), .number(m == 0 ? number : 4'(seed[7:4] % 9)), .one(one[m]), .kept(kept[m]));
    master #(.K(m + 5)) j (.clk, .seed, .from(m == 1 ? turned[m] : in[m]), .number(4'(seed[11:8] % 9)), .one(other[m]), .kept(others[m]));
  end
  assign few = {out[6][1], out[4][1], out[2][1], out[0][1]};
  master #(.N(4), .K(9)) k (.clk, .seed, .from(few), .number({1'b0, seed[14:12]} % 5), .one(fewer), .kept(left));
  answer_t [7:0] row;
  assign row = in[2];
  assign plain = row[seed[17:15]];

  always_ff @(posedge clk) begin
    cycle <= cycle + 1;
    seed  <= {seed[62:0], seed[63] ^ seed[61] ^ seed[60] ^ seed[4]};
    sum   <= {sum[248:0], sum[255:249]} ^ 256'(one) ^ {256'(other) << 3} ^ {256'(fewer) << 70} ^ {256'(plain) << 31} ^ 256'(kept) ^ {256'(others) << 17} ^ {256'(left) << 90};
    if (cycle == 2000) begin
      $display("ERRORPORT %h", sum);
      $finish;
    end
  end
endmodule
