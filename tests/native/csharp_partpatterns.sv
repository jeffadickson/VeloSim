// Patterns for unpacked arrays of packed arrays: each item takes the width of its part, and a default written for
// one element fills its parts.
typedef struct packed {logic [7:0] x; logic [2:0] y;} s_t;
module blocks;
  logic [2:0] c = 1; logic [7:0] z = 7;
  logic [1:0][7:0] a [2], b [2] = '{'{8'h5, 3'h1}, '{1: 3'h1, 0: 9}}, d [2], e [2]; s_t [1:0] g [2];
  assign a = '{'{z, c}, '{1: c, 0: 9}};
  always_comb d = '{'{z, c}, '{1: c, default: 9}};
  always_comb g = '{'{'{z, c}, '{c, z}}, '{default: '{c, c}}};
  initial begin #1 e = '{'{z, c}, '{1: c, 0: 9}}; $display("%h %h", a[0], a[1]); $display("%h %h", b[0], b[1]); $display("%h %h", d[0], d[1]); $display("%h %h", e[0], e[1]);
  e <= '{'{c, c}, '{z, z}}; #1 $display("%h %h", e[0], e[1]); $display("%h %h", g[0], g[1]);
  e[1] = '{c, z}; $display("%h", e[1]); end
endmodule
module t;
  blocks blocks();
  logic [2:0] c = 1; logic [7:0] z = 7;
  logic [1:0][7:0] a [2]; logic [7:0] b [2]; s_t [1:0] g [2]; logic [1:0][7:0] p; logic [1:0][7:0] k [2][2]; s_t [1:0] h;
  initial begin
    #10;
    a = '{default: z}; $display("1 %h %h", a[0], a[1]);
    a = '{default: 16'h0102}; $display("2 %h %h", a[0], a[1]);
    a = '{'{default: z}, '{default: c}}; $display("3 %h %h", a[0], a[1]);
    a = '{0: '{default: z}, default: 3}; $display("4 %h %h", a[0], a[1]);
    b = '{'{default: 1'b1}, '{default: c[0]}}; $display("5 %h %h", b[0], b[1]);
    b = '{default: 1'b1}; $display("6 %h %h", b[0], b[1]);
    g = '{default: '{c, c}}; $display("7 %h %h", g[0], g[1]);
    g = '{'{default: '{c, c}}, '{'{z, c}, '{default: z}}}; $display("8 %h %h", g[0], g[1]);
    p = '{default: z}; $display("9 %h", p); p = '{default: 1'b1}; $display("10 %h", p);
    k = '{'{default: z}, '{default: '{z, c}}}; $display("11 %h %h %h %h", k[0][0], k[0][1], k[1][0], k[1][1]);
    g = '{default: 5}; $display("13 %h %h", g[0], g[1]);
    h = '{default: 5}; $display("14 %h", h); a = '{default: '1}; $display("15 %h", a[0]);
    $finish; end
endmodule
