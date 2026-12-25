// Wires that hold records are kept field by field. Whatever reads or writes one whole must see the same value.
package records;
  typedef struct packed {logic [7:0] id; logic [47:0] addr; logic [3:0] kind; logic last;} head_t;
  typedef struct packed {head_t aw; logic aw_valid; logic [63:0] data; logic w_valid; logic b_ready;} request_t;
  typedef struct packed {logic [3:0] tag; request_t req;} tagged_t;
  typedef union packed {request_t r; logic [$bits(request_t)-1:0] bits;} view_t;
endpackage

module buffer import records::*; (input logic clk, input logic load, input request_t in, output request_t out);
  request_t held;
  logic full = 0;
  always_ff @(posedge clk) begin
    full <= load;
    if (load) held <= in;
  end
  assign out = full ? held : in;
endmodule

module spread import records::*; #(parameter int N = 4)
    (input request_t in, input logic [1:0] to, input logic [N-1:0] stop, output request_t [N-1:0] out, output logic busy);
  always_comb begin
    out  = '0;
    busy = 1'b0;
    for (int i = 0; i < N; i++) begin
      out[i].aw       = in.aw;
      out[i].aw_valid = 1'b0;
      if (to == i) out[i].aw_valid = in.aw_valid;
      out[i].data     = in.data;
      if (stop[i]) begin
        out[i].data = '1;
        busy        = 1'b1;
      end
      out[i].w_valid  = in.w_valid & ~stop[i];
      out[i].b_ready  = in.b_ready;
    end
  end
endmodule

module change import records::*; (input request_t in, input logic [7:0] id, output request_t out);
  always_comb begin
    out       = in;
    out.aw.id = id;
    if (in.aw.last) out.aw.addr[15:8] = in.aw.addr[7:0];
    out.data[7:0] = out.data[15:8] ^ out.aw.id;
  end
endmodule

module recordfields;
  import records::*;
  bit clk;
  logic [31:0] cycle = 0, sum = 0;
  logic [63:0] seed = 64'h9e3779b97f4a7c15;
  request_t first, buffered, changed, mixed, masked, later, swapped, viewed, chosen;
  request_t [3:0] ways, back;
  tagged_t marked, remarked;
  view_t view;
  logic busy;
  logic [3:0] stop;
  logic [139:0] longer;
  logic signed [79:0] narrow;
  logic signed [99:0] extended;
  logic [79:0] cut;
  logic [127:0] single;
  logic [3:0] kinds[4];
  logic [47:0] address;
  logic [7:0] number;
  logic last;

  always #1 clk = ~clk;

  assign first.aw.id   = seed[7:0];
  assign first.aw.addr = {seed[23:8], seed[63:32]};
  assign {first.aw.kind, first.aw.last, first.aw_valid} = seed[29:24];
  assign first.data    = seed * 3;
  assign {first.w_valid, first.b_ready} = seed[31:30];
  assign stop = seed[35:32];

  buffer i_buffer (.clk, .load(seed[40]), .in(first), .out(buffered));
  spread i_spread (.in(buffered), .to(seed[42:41]), .stop, .out(ways), .busy);
  for (genvar i = 0; i < 4; i++) begin : way
    change i_change (.in(ways[i]), .id(8'(i + cycle)), .out(back[i]));
    assign kinds[i] = back[i].aw.kind;
  end

  assign chosen  = back[seed[44:43]];
  assign mixed   = seed[45] ? {back[0].aw, ways[1][66:0]} : back[2] ^ ways[3];
  assign masked  = (mixed & {$bits(request_t){seed[46]}}) | (~ways[2] & {ways[0][63:0], 64'h0123456789abcdef});
  assign marked  = '{tag: seed[50:47], req: masked};
  assign remarked = {marked.req[3:0], marked.tag, marked.req[$bits(request_t)-1:4]};
  assign longer  = remarked;
  assign narrow  = signed'(remarked[100:21]);
  assign extended = narrow;
  assign cut     = 80'(back[1] + ways[2]);
  assign view.r  = back[3];
  assign viewed  = view.bits;
  assign {last, address, number} = {viewed.aw.last, viewed.aw.addr, viewed.aw.id};
  for (genvar i = 0; i < 128; i++) assign single[i] = back[i / 32].data[i % 32] ^ ways[3].aw.id[i % 8];

  // The value read here is the one before the block changes it.
  always_comb begin
    swapped      = back[0];
    later        = swapped;
    swapped.aw   = back[1].aw;
    swapped.data = later.data + 1;
    if (seed[51]) later.aw = ways[0].aw;
  end

  function automatic logic [31:0] mix(logic [31:0] s, logic [159:0] v);
    for (int i = 0; i < 160; i += 32) s = {s[26:0], s[31:27]} ^ v[i+:32] + 32'h9e3779b9;
    return s;
  endfunction

  logic [31:0] next;
  always_comb begin
    next = mix(sum, 160'(chosen));
    next = mix(next, 160'(mixed));
    next = mix(next, 160'(masked));
    next = mix(next, 160'(longer));
    next = mix(next, {60'b0, extended});
    next = mix(next, {80'b0, cut});
    next = mix(next, 160'(viewed));
    next = mix(next, {32'b0, single});
    next = mix(next, 160'(swapped));
    next = mix(next, 160'(later));
    next = mix(next, {99'b0, busy, last, address, number, 3'b0});
    next = mix(next, {144'b0, kinds[0], kinds[1], kinds[2], kinds[3]});
  end

  always_ff @(posedge clk) begin
    cycle <= cycle + 1;
    seed  <= {seed[62:0], seed[63] ^ seed[61] ^ seed[60] ^ seed[4]} + 64'(cycle);
    sum   <= next;
    if (cycle == 1000) begin
      $display("RECORDFIELDS %h %h %h", sum, chosen, later);
      $finish;
    end
  end
endmodule
