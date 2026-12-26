// A record travels between two modules as a whole, and each side reads single bits of a piece of it. No bit depends on itself.
package p;
  typedef struct packed {logic req; logic [1:0] kind; logic suspend; logic [20:0] addr; logic he;} cmd_t;
  typedef struct packed {logic [75:0] data; logic done; logic busy;} rsp_t;
endpackage
module bank import p::*; (input logic clk, input logic req, suspend, input logic [20:0] addr, output logic done, busy, output logic [75:0] data);
  logic [2:0] st = 0; logic [7:0] n = 0;
  always_ff @(posedge clk) begin if (req) n <= n + addr[7:0]; st <= n[2:0]; end
  always_comb begin
    done = '0;
    unique case (st)
      1: done = 1'b1;
      2: if (suspend) done = 1'b0; else if (n > 8'd100) done = 1'b1;
      default: ;
    endcase
  end
  assign busy = st == 4, data = {n, 60'(n), ~n};
endmodule
module banks import p::*; (input logic clk, input cmd_t [1:0] cmd_i, output rsp_t [1:0] rsp_o);
  for (genvar i = 0; i < 2; i++) begin : g
    bank b(.clk, .req(cmd_i[i].req), .suspend(cmd_i[i].suspend), .addr(cmd_i[i].addr), .done(rsp_o[i].done), .busy(rsp_o[i].busy), .data(rsp_o[i].data));
  end
endmodule
module core import p::*; (input logic clk, input logic [23:0] seed, input rsp_t rsp_i, output cmd_t cmd_o);
  logic wait_q = 0, done, ready;
  assign done = rsp_i.done;
  assign ready = !wait_q | done;
  always_ff @(posedge clk) wait_q <= cmd_o.req | (wait_q & !done);
  assign cmd_o = '{req: seed[0] & ready & !rsp_i.busy, kind: seed[2:1], suspend: seed[3], addr: seed[23:3] ^ rsp_i.data[20:0], he: ^seed};
endmodule
module csharp_foldedreads;
  import p::*;
  logic clk = 0; always #5 clk = ~clk;
  logic [23:0] x = 24'h13579b; int n = 0; logic [63:0] sum = 0;
  cmd_t [1:0] cmd; rsp_t [1:0] rsp;
  banks b(.clk, .cmd_i(cmd), .rsp_o(rsp));
  for (genvar i = 0; i < 2; i++) begin : c core k(.clk, .seed(x ^ 24'(i * 77)), .rsp_i(rsp[i]), .cmd_o(cmd[i])); end
  always @(posedge clk) begin
    x <= {x[22:0], x[23] ^ x[22] ^ x[21] ^ x[16]}; n <= n + 1;
    sum <= {sum[62:0], sum[63]} ^ 64'(cmd) ^ rsp[0][63:0] ^ {rsp[1][31:0], rsp[1][77:46]};
    if (n == 200) begin $display("FOLDEDREADS %h", sum); $finish; end
  end
endmodule
