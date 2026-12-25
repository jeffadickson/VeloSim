// Functions that use some fields of a structure, and arrays of structures that go through ports as a whole.
package bus_pkg;
  typedef struct packed { logic valid; logic [7:0] data; logic ready; logic [69:0] user; } req_t;
  typedef struct packed { logic [2:0] kind; logic [4:0] sum; } check_t;
  function automatic check_t check(req_t r);
    check_t c;
    c.kind = r.user[2:0];
    c.sum = r.user[7:3] ^ 5'(r.data);
    return c;
  endfunction
  function automatic logic [7:0] mix(logic [7:0] a, req_t r);
    return a ^ {r.ready, 7'(r.user[69:60])};
  endfunction
endpackage
module relay import bus_pkg::*; (input req_t i [3], output req_t o [0:2]);
  assign o = i;
endmodule
module row import bus_pkg::*; (input req_t i [2:0], output req_t o [2:0], input logic [7:0] key);
  for (genvar k = 0; k < 3; k++) begin : g
    assign o[k].user = {i[k].user[61:0], key};
    assign o[k].data = 8'(check(i[k])) + key;
    assign o[k].valid = ^mix(key, i[k]);
    assign o[k].ready = &3'(check(i[k]) >> 5);
  end
endmodule
module t;
  import bus_pkg::*;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [31:0] x = 32'h1234567;
  int n = 0;
  req_t a [3], b [3], c [2:0], d [2][3], e[2:0];
  relay r0(.i(a), .o(b));
  row w0(.i(b), .o(c), .key(x[7:0]));
  relay r1(.i(c), .o(d[1]));
  assign e = d[1];
  assign d[0] = b;
  // Each field goes round once: user makes data, data makes valid and ready.
  for (genvar k = 0; k < 3; k++) begin : g
    assign a[k].user = {x, 32'(x * (k + 3)), 6'(k)};
    assign a[k].data = e[k].user[9:2] ^ {8{k == 1}};
    assign a[k].ready = e[k].data[3];
    assign a[k].valid = e[k].valid & e[k].ready & d[0][k].ready;
  end
  always @(posedge clk) begin
    x <= {x[30:0], x[31] ^ x[21] ^ x[1] ^ x[0]};
    n <= n + 1;
    if (n % 8 == 0) for (int k = 0; k < 3; k++) $display("%0d %h %h %h", n, a[k], e[k], d[0][k]);
    if (n == 200) begin $display("LOOPCALL_OK"); $finish; end
  end
endmodule
