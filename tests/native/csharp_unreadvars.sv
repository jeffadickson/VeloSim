// A function may read a whole bus into a variable that nothing uses. Its callers depend only on the rest.
typedef struct packed { logic valid; logic [7:0] data; logic [69:0] user; logic ready; } bus_t;
function automatic logic [3:0] check(bus_t b);
  logic [3:0] r;
  logic unused, unused_too;
  logic [79:0] copy;
  unused = ^b;
  copy = b;
  unused_too = |copy;
  r = b.data[3:0] ^ b.user[5:2];
  return r;
endfunction
function automatic logic [3:0] used(bus_t b);
  logic odd;
  odd = ^b;
  return {odd, 3'(check(b))};
endfunction
module t;
  logic clk = 0;
  always #5 clk = ~clk;
  logic [31:0] x = 32'hcafe1234;
  int n = 0;
  bus_t a, b;
  logic [3:0] c, d;
  assign c = check(a);
  assign d = used(b);
  assign a.data = x[7:0];
  assign a.user = {38'(x), x};
  assign a.valid = c[0] ^ x[9];   // follows from other fields
  assign a.ready = c[1] & a.valid;
  assign b = {a.valid, 8'(c), a.user, a.ready};
  always @(posedge clk) begin
    x <= {x[30:0], x[31] ^ x[21] ^ x[1] ^ x[0]};
    n <= n + 1;
    $display("%h %h %h %h", a, b, c, d);
    if (n == 40) begin $display("UNREADVARS_OK"); $finish; end
  end
endmodule
