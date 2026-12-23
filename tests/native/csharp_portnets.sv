// Nets joined through inout ports, interface members and pulls.
module pass (inout wire [7:0] ci, inout wire [7:0] co);
  assign co = ci;
endmodule
interface Tri;
  tri [7:0] data, shared;
  wire [1:0] w;
  logic en;
  assign w = en ? 2'd3 : 2'bzz;
endinterface
module drives (inout tri [7:0] data);
  assign data = 8'h77;
endmodule
module t_up (inout tri1 z); endmodule
module t_down (inout tri0 z); endmodule
module up (inout wire z); t_up u (z); endmodule
module down (inout wire z); t_down u (z); endmodule
module switched (inout wire a, input wire en);
  assign a = en ? 1'b0 : 1'bz;
endmodule
module nibble (inout wire [3:0] z); assign z = 4'h9; endmodule
module silent (output wire z); endmodule

module t;
  logic [7:0] pi;
  wire [7:0] wi, po;
  assign wi = pi;
  pass p (.ci(wi), .co(po));

  Tri bus ();
  drives d (.data(bus.data));
  logic oe, oe2;
  assign bus.shared = oe ? 8'ha5 : 8'hzz;
  assign bus.shared = oe2 ? 8'h3c : 8'hzz;
  logic [1:0] va;
  assign bus.w = va;

  tri high, low;
  up u1 (high);
  down u0 (low);

  wire open, copy;
  logic en;
  pullup (open);
  assign copy = open;
  switched s (.a(open), .en(en));

  wire [3:0] sliced;
  nibble n (.z(sliced[3:0]));
  wire unused;
  pullup (unused);
  silent q (.z(unused));

  initial begin
    pi = 8'h3c;
    oe = 1;
    oe2 = 0;
    en = 0;
    bus.en = 0;
    va = 2;
    #1;
    if (po !== 8'h3c || bus.data !== 8'h77 || bus.shared !== 8'ha5 || bus.w !== 2) $stop;
    if (high !== 1 || low !== 0 || copy !== 1 || sliced !== 4'h9 || unused !== 1) $stop;
    oe = 0;
    oe2 = 1;
    en = 1;
    #1 if (bus.shared !== 8'h3c || copy !== 0) $stop;
    $display("PORTNETS_OK");
    $finish;
  end
endmodule
