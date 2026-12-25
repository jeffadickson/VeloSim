// Fields of structures in unpacked arrays that feed each other. No field depends on itself.
package bus_pkg;
  typedef struct packed { logic valid; logic [7:0] data; logic ready; logic [69:0] user; } req_t;
  typedef struct packed { logic valid; logic [7:0] data; logic ready; logic [1:0] tag; } rsp_t;
endpackage
module device import bus_pkg::*; (input req_t i, output rsp_t o, input logic [7:0] key);
  assign o.ready = key[0];
  assign o.valid = i.valid & o.ready;
  assign o.data = i.data ^ key;
  assign o.tag = {i.ready, ^i.user};
endmodule
module socket import bus_pkg::*; #(int N = 4) (input req_t h, output rsp_t r, input logic [1:0] sel, input logic [7:0] key);
  req_t u_o [N+1];
  rsp_t u_i [N+1];
  for (genvar i = 0; i < N; i++) begin : g
    logic on;
    assign on = sel == 2'(i);
    assign u_o[i].valid = h.valid & on;
    assign u_o[i].data = on ? h.data : 8'hff;
    assign u_o[i].ready = h.ready;
    assign u_o[i].user = on ? h.user : '0;
    device d(.i(u_o[i]), .o(u_i[i]), .key(key ^ 8'(i)));
  end
  assign u_o[N] = '0;
  assign u_i[N] = '0;
  logic ready;
  rsp_t p;
  always_comb begin
    ready = u_i[N].ready;
    for (int k = 0; k < N; k++) if (sel == 2'(k)) ready = u_i[k].ready;
  end
  always_comb begin
    p = u_i[N];
    for (int k = 0; k < N; k++) if (sel == 2'(k)) p = u_i[k];
  end
  assign r.ready = h.valid & ready;
  assign r.valid = p.valid;
  assign r.data = p.data;
  assign r.tag = p.tag;
endmodule
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  import bus_pkg::*;
  req_t h; rsp_t r, first;
  logic [31:0] x = 32'h1234567;
  int n = 0;
  socket #(4) a(.h(h), .r(r), .sel(x[9:8]), .key(x[23:16]));
  // What the bus answers decides what is sent next to it in the same step.
  assign h.valid = x[0];
  assign h.data = r.ready ? x[7:0] : ~x[7:0];
  assign h.ready = r.valid ^ x[3];
  assign h.user = {62'(x), r.data};
  always @(posedge clk) begin
    x <= {x[30:0], x[31] ^ x[21] ^ x[1] ^ x[0]};
    n <= n + 1;
    if (n % 16 == 0) $display("%0d %h %h %h", n, h, r, a.p);
    if (n == 400) begin $display("LOOPARR_OK"); $finish; end
  end
endmodule
