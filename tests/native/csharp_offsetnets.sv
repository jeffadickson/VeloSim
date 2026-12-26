// Selects of an inout port count from the range of the port, whatever range the net outside has,
// and a pull is stronger than a weak driver.
module pad #(parameter int N = 1) (inout wire [N-1:0] io, input logic en, input logic [N-1:0] d);
  assign io = en ? d : 'z;
endmodule
module pads #(parameter int N = 1) (inout wire [N-1:0] io, input logic en, input logic [N-1:0] d);
  pad #(N / 2) low (.io(io[N/2-1:0]), .en, .d(d[N/2-1:0]));
  pad #(N - N / 2) high (.io(io[N-1:N/2]), .en, .d(d[N-1:N/2]));
endmodule
module wide_view(inout wire signed [7:0] io, output int seen);
  assign seen = io;
endmodule
module t;
  wire [9:2] a; wire [7:0] b; wire [0:7] c; wire [79:10] w; int seen;
  logic e = 1; logic [7:0] d = 8'hc5; logic [69:0] dw = {6'h2a, 64'h0123456789abcdef};
  pads #(8) p0(a, e, d), p1(b, e, d), p2(c, e, d); pads #(70) p3(w, e, dw);
  wide_view v(a, seen);
  assign a = 'z, b = 'z, c = 'z, w = 'z;

  tri1 [3:0] up; tri0 [69:0] down; tri1 [3:0] same; wire held;
  assign (weak0, weak1) up = d[3:0];
  assign (weak0, weak1) down = dw;
  assign (supply0, weak1) same = d[3:0];
  assign (weak0, weak1) held = 1'b0;
  pullup (held);

  task show;
    #1 $display("%h %h %h %h %0d", a, b, c, w, seen);
    $display("%b %h %b %b", up, down, same, held);
  endtask
  initial begin
    show; d = 8'h3a; dw = ~dw; show;
    e = 0; #1 $display("%b %b %b %b", a === 'z, b === 'z, c === 'z, w === 'z);
    $finish;
  end
endmodule
