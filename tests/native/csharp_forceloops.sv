// Forces that follow expressions in a design with loops in its logic (IEEE 1800-2023 10.6.2).
module core(input logic clk, input logic [7:0] in, output logic [7:0] out, output logic done);
  logic [7:0] a, b, c, far, r = 0, q = 0;
  // Each block reads what the other writes, and writes a default before the real value.
  always_comb begin a = '0; b = '0; if (in[0]) a = c + 1; else b = in ^ 8'h3; if (in[1]) b = in + 1; end
  always_comb begin c = '0; done = 1'b0; c = b | 8'h10; if (a > 8'h12) done = 1'b1; end
  assign out = a ^ far;
  assign far = r + c;
  always_ff @(posedge clk) begin r <= r + 1; q <= out; end
endmodule
module idle(input logic clk, output logic [7:0] n); always_ff @(posedge clk) n <= n + 1; initial n = 0; endmodule
module t;
  logic clk = 0, done;
  logic [7:0] in = 0, out, n, src = 8'h20;
  core u(.*);
  idle i(.*);
  task tick; #1 clk = 1; #1 clk = 0; #1 $display("%0d %b %h %h %h %h %h %b", n, clk, in, u.a, u.b, u.c, out, done); endtask
  initial begin
    for (int k = 0; k < 4; k++) begin in = 8'(k); tick(); end
    force u.b = src + u.r;          // follows a register and a variable
    for (int k = 0; k < 4; k++) begin in = 8'(k + 1); tick(); end
    src = 8'h40; #1 $display("%h %h", u.b, u.c);
    force u.far = u.c + 8'h2;       // follows logic that another force drives
    tick(); in = 8'h7; tick();
    src = 8'h50; #1 $display("%h %h %h", u.b, u.far, out);
    force u.c[3:0] = in[3:0];       // a part, in the loop itself
    for (int k = 0; k < 3; k++) begin in = in + 3; tick(); end
    release u.b; tick(); in = 1; tick();
    release u.c; release u.far; tick(); in = 2; tick();
    $display("FORCELOOPS_OK");
    $finish;
  end
endmodule
