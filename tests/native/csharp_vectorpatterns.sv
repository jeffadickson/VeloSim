// Assignment patterns for packed vectors, in every place that gives the pattern its type.
package pk_g1; localparam logic DC = 1'b1; typedef struct packed { logic [7:0] r; logic [2:0] s; logic e; } o_t; endpackage
module t_g1;
  logic [7:0] a, b, c, l; pk_g1::o_t [1:0] o; pk_g1::o_t so; logic v = 1; logic [31:0] p; logic [3:0][1:0] m2;
  assign a = '{default: pk_g1::DC};
  assign b = '{default: 1'b1};
  assign c = '{default: v};
  assign o[1].r = '{default: pk_g1::DC};
  assign o[1].s = '{default: v};
  assign o[0] = '{default: pk_g1::DC};
  always_comb begin l = '{default: v}; l[0] = 0; so.r = '{default: v}; so.s = '{default: 1'b1}; so.e = 0; p = '{default: 1}; m2 = '{default: 1'b1}; end
  localparam logic [7:0] K = '{default: pk_g1::DC}, K2 = '{default: 1'b1};
  function automatic logic [7:0] f(logic x); logic [7:0] r; r = '{default: x}; return r; endfunction
  localparam logic [7:0] K3 = f(1);
  initial #1 $display("%b %b %b %b %b %b %b %h %b %b %b %b %b", a, b, c, o, l, so, f(v), p, K, K2, K3, m2, 8'b0);
endmodule
module t_k6; parameter W=12; logic v=1; logic [W-1:0] a; logic [1:0][W-1:0] b; logic [3:0][1:0] c; logic [W-1:0] d;
 assign b[1][W-1:4] = '{default: v}; assign b[1][3:0]=0; assign b[0][3:0] = '{default: v}; assign b[0][W-1:4]='0; assign c[2:1]='{2, 1}; assign c[3]=0; assign c[0]=0;
 always_comb begin a=0; a[W-1:8] = '{default: v}; d=0; d[2+:3]='{default:v}; end
 initial #3 $display("%b %b %b %b", a, b, c, d); endmodule
module sub_g3(input logic [7:0] x, input logic [1:0][3:0] y); initial #5 $display("sub_g3 %b %b", x, y); endmodule
module t_g3;
  typedef struct packed { logic [7:0] r; logic [1:0][3:0] q; } o_t;
  typedef logic [7:0] byte_t;
  logic v = 1, z = 0; 
  logic [1:0][3:0] a, b, c, d; logic [3:0] e, f, g, h; o_t s, s2; o_t [1:0] ss; logic [7:0] un [0:1]; logic [2:0][1:0][1:0] m3;
  logic [1:0][3:0] i1 = '{default: 1'b1}; logic [3:0] i2 = '{default: 1'b1}, i3 = '{3: 1'b1, default: 1'b0}; wire [3:0] w = '{default: v};
  assign a = '{default: v};       // 0001_0001
  assign b = '{1, 2};             // 0001_0010
  assign c = '{1: v, default: 2};
  assign e = '{v, z, z, v};
  assign f = '{0: v, default: z};
  assign s.q = '{default: v};
  assign s.r = '{default: v};
  assign ss[0].q = '{3, 4};
  assign ss[0].r = '{7: 1'b1, default: 1'b0};
  assign ss[1] = '{r: '{default: 1'b1}, q: '{default: '{default: v}}};
  assign m3[1] = '{default: v}; assign m3[0] = '{default: 2'b10}; assign m3[2] = '{default: '{default: 1'b1}};
  assign un[0] = '{default: v}; assign un[1] = '{default: '1};
  always_comb begin d = '{default: v}; d[0] = '{default: v}; g = '{v, z, z, v}; h = '{0: v, default: z}; s2 = '{'{default: v}, '{'{default: v}, 4'd2}}; end
  logic [3:0] q1, q2; initial begin q1 <= '{default: v}; q2 = v ? '{default: v} : '{default: z}; end
  sub_g3 u(.x('{default: 1'b1}), .y('{default: v}));
  function automatic logic [3:0] fn(logic [3:0] x); return x; endfunction
  function automatic logic [3:0] fr(logic x); return '{default: x}; endfunction
  initial begin #2 $display("%b %b %b %b", a, b, c, d); $display("%b %b %b %b", e, f, g, h); $display("%b %b %b", s, s2, ss); $display("%b %b %b %b", m3[1], m3[0], m3[2], {un[0], un[1]});
   $display("%b %b %b %b", i1, i2, i3, w);
   $display("%b %b %b %b %b", q1, q2, fn('{default: v}), fr(v), byte_t'{default: v});
   end
endmodule
module t_o1;
  typedef struct packed { logic valid; logic [6:0] a; } e_t;
  e_t q [3:0][1:0];
  e_t d [3:0][1:0];
  int m [0:1][0:2];
  logic clk = 0;
  always #5 clk = ~clk;
  logic rst = 1;
  always_ff @(posedge clk) begin
    if (rst) begin
      for (int i = 0; i < 4; i++) q[i] <= '{default: 0};
      for (int i = 0; i < 2; i++) m[i] <= '{default: i + 3};
    end else begin
      q <= d;
      for (int i = 0; i < 2; i++) m[i] <= '{i, 7, 9};
    end
  end
  initial begin
    for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) d[i][j] = '{1, 7'(i*2+j)};
    for (int i = 0; i < 4; i++) q[i] = '{default: 8'h55};
    @(posedge clk); #7 $display("%h %h %0d %0d", q[0][0], q[3][1], m[0][2], m[1][0]);
    rst = 0;
    @(posedge clk); #7 $display("%h %h %0d %0d %0d", q[0][0], q[3][1], m[1][0], m[1][1], m[0][2]);
  end
endmodule
// An array of one element is still an array when a nonblocking default clears it.
module t_n1; logic clk = 0; logic [7:0] a [1], b [2];
  logic [1:0][3:0] c [1];
  always @(posedge clk) begin a <= '{default: 8'h3}; b <= '{default: 8'h4}; c <= '{default: '1}; end
  initial begin a[0] = 9; #60 clk = 1; #1 $display("%h %h %h %h", a[0], b[0], b[1], c[0]); end
endmodule
module t; t_n1 i_n1(); t_g1 i_g1(); t_k6 i_k6(); t_g3 i_g3(); t_o1 i_o1();
  initial #100 begin $display("VECTORPATTERNS_OK"); $finish; end
endmodule
