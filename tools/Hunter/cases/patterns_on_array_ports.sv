// Patterns on array ports: each item takes the type of the element or member that it is for (IEEE 1800-2023 10.9).
typedef struct packed {logic [7:0] f0; logic [7:0] f1; logic [2:0] f2;} s_t;
module m0 #(parameter N = 4) (input s_t in1 [N], input logic [7:0] in2 [3], input logic [7:0] in3 [1:0][2], input logic [1:0][7:0] in4 [2],
  input logic signed [15:0] in5 [3:1], input logic [99:0] in6 [2], input real in7 [2], input string in8 [2], input byte in9 [2] = '{default: 3}, input int in10 [4]);
endmodule
module t;
  logic [2:0] c = 1; logic [31:0] f = 32'h12345678; logic [7:0] z = 7; logic signed [3:0] n = -1; string s = "ab";
  int k [4] = '{1, 2, 3, 4};
  m0 u(.in1('{'{f0:f, f1:12'h1, f2:c[1:1]}, '{f0:2'h3, f1:c, f2:7}, (0), '{f0:c, f1:0, f2:2}}), .in2('{z, 8'(z + 1), {c, 1'b1}}),
    .in3('{'{z, c}, '{default: {c, c}}}), .in4('{'{z, c}, '{1: c, 0: 9}}), .in5('{n, {n}, c}), .in6('{default: {c, 80'd1}}), .in7('{c, 1.5}), .in8('{s, "x"}), .in10('{2{n, 5}}));
  m0 #(2) w('{2{'{f, c, z}}}, '{2: z, default: c}, '{default: 1}, '{default: '1}, '{3: n, 2: 1, 1: 0}, '{{z, z}, n}, '{0.5, 1}, '{default: "q"}, '{n, z}, k);
  task show;
    $display("%h %h %h %h", u.in1[0], u.in1[1], u.in1[2], u.in1[3]); $display("%h %h %h", u.in2[0], u.in2[1], u.in2[2]);
    $display("%h %h %h %h", u.in3[1][0], u.in3[1][1], u.in3[0][0], u.in3[0][1]); $display("%h %h", u.in4[0], u.in4[1]); $display("%h %h %h", u.in5[3], u.in5[2], u.in5[1]);
    $display("%h %h", u.in6[0], u.in6[1]); $display("%0.1f %0.1f %s %s %0d %0d", u.in7[0], u.in7[1], u.in8[0], u.in8[1], u.in9[0], u.in9[1]); $display("%0d %0d %0d %0d", u.in10[0], u.in10[1], u.in10[2], u.in10[3]);
    $display("%h %h", w.in1[0], w.in1[1]); $display("%h %h %h", w.in2[0], w.in2[1], w.in2[2]); $display("%h %h", w.in3[1][0], w.in4[1]); $display("%h %h %h", w.in5[3], w.in5[2], w.in5[1]);
    $display("%h %h %0.1f %s %0d %0d %0d", w.in6[0], w.in6[1], w.in7[0], w.in8[1], w.in9[0], w.in9[1], w.in10[3]);
  endtask
  initial begin #1 show; c = 3; z = 8'h85; k[3] = 9; n = 2; s = "cd"; #1 show; $finish; end
endmodule
