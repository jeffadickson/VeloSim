// Elements of arrays read and written through interface ports. The parameter of the interface is a record.
typedef struct packed {bit [7:0] lanes; bit [7:0] width;} size_t;
typedef struct packed {logic [2:0] kind; logic valid;} entry_t;

interface bus #(parameter size_t SIZE = '{lanes: 2, width: 3}) (input logic clk);
  logic [SIZE.lanes-1:0][SIZE.width-1:0] request, reply;
  logic [0:3][7:0] rising;
  logic [2:0][1:0][4:0] deep;
  logic [3:0][70:0] wide;
  entry_t [2:0] entries;
  logic [3:0][7:0] memory [0:2];
  modport source(input clk, output request, rising, deep, wide, entries, memory, input reply);
endinterface

module source #(parameter size_t SIZE = '{lanes: 2, width: 3}) (bus.source m, input logic [47:0] v, input logic [1:0] at,
                                                               output logic [47:0] seen, output logic [11:0] one);
  for (genvar i = 0; i < SIZE.lanes; i++) begin : lane
    always_comb m.request[i] = v[12*i+:12];
    assign seen[12*i+:12] = m.reply[i];
  end
  assign one = m.reply[at];
  always_comb begin
    m.rising = '0;
    m.rising[at] = v[7:0];
    m.rising[3][3:0] = v[11:8];
  end
  always_comb begin
    m.deep = '1;
    m.deep[1] = v[9:0];
    m.deep[2][at[0]] = v[14:10];
    m.deep[0][1][2] = v[0];
  end
  always_ff @(posedge m.clk) begin
    m.wide[at] <= {v[22:0], v};
    m.entries[1] <= v[3:0];
    m.entries[2].kind <= v[6:4];
    m.memory[1][at] <= v[7:0];
    m.memory[at[0]][2][3:0] <= v[15:12];
  end
endmodule

// The whole interface as a port, without a modport.
module mirror #(parameter size_t SIZE = '{lanes: 2, width: 3}) (bus m, input logic [1:0] at, output logic [11:0] sum);
  for (genvar i = 0; i < SIZE.lanes; i++) assign m.reply[i] = ~m.request[SIZE.lanes-1-i];
  always_comb sum = m.request[at] ^ 12'(m.memory[1][at]) ^ 12'(m.wide[at][70:60]) ^ 12'(m.entries[2:1]) ^ 12'(m.deep[1][0]);
endmodule

module pair(bus m[1:0], input logic [47:0] v, output logic [11:0] mixed);
  assign m[0].request[1] = v[11:0];
  assign m[0].request[0] = v[23:12];
  assign m[0].request[3:2] = v[47:24];
  assign m[1].request = ~v;
  assign mixed = m[1].request[2] ^ m[0].request[1];
endmodule

module t;
  localparam size_t SIZE = '{lanes: 4, width: 12};
  localparam logic [47:0] V = 48'h123456789abc;
  logic clk = 0;
  logic [47:0] v, seen;
  logic [1:0] at;
  logic [11:0] one, sum, mixed;
  bus #(.SIZE(SIZE)) link(.clk);
  bus #(.SIZE(SIZE)) links[1:0](.clk);
  source #(.SIZE(SIZE)) a(.m(link), .*);
  mirror #(.SIZE(SIZE)) b(.m(link), .at, .sum);
  pair c(.m(links), .v, .mixed);
  initial begin
    link.wide = '0;
    link.entries = '0;
    foreach (link.memory[i]) link.memory[i] = '0;
    v = V;
    for (int i = 0; i < 4; i++) begin
      at = 2'(i);
      #1 clk = 1;
      #1 clk = 0;
      #1;
      if (link.request !== V || seen !== ~{V[11:0], V[23:12], V[35:24], V[47:36]}) $stop;
      if (one !== ~V[47-12*i-:12] || mixed !== (~V[35:24] ^ V[11:0])) $stop;
      if (link.rising[i] !== (i == 3 ? 8'hba : 8'hbc) || link.rising[3][3:0] !== 4'ha) $stop;
      if (link.deep[1] !== V[9:0] || link.deep[2][i%2] !== V[14:10] || link.deep[2][1-i%2] !== '1 || link.deep[0] !== 10'h37f) $stop;
      if (link.wide[i] !== {V[22:0], V} || link.entries !== 12'h6c0) $stop;
      if (link.memory[1][i][7:4] !== 4'hb) $stop;
      if (sum !== (V[12*i+:12] ^ 12'(link.memory[1][i]) ^ 12'(V[22:12]) ^ 12'h06c ^ 12'(V[4:0]))) $stop;
    end
    if (links[0].request !== {V[47:24], V[11:0], V[23:12]} || links[1].request !== ~V) $stop;
    if (link.memory[1][3] !== 8'hbc || link.memory[1][2] !== 8'hb9 || link.memory[0] !== 32'h00090000 || link.memory[2] !== '0) $stop;
    $display("PORTELEMENTS_OK");
    $finish;
  end
endmodule
