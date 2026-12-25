// random design, seed 88200312
typedef enum logic signed [1:0] {E0_0 = 2'sh0, E0_1 = 2'sh2, E0_2 = 2'sh1} e0_t;
typedef enum logic [1:0] {E1_0 = 2'h3, E1_1 = 2'h1, E1_2 = 2'h0} e1_t;
typedef struct packed {logic [1:0][3:0] f0; e1_t f1; e1_t f2; logic [30:0] f3;} s0_t;
typedef struct packed {logic [30:0] f0; logic [159:0] f1;} s1_t;
module bank #(parameter int N = 0) (input logic clk, input logic [63:0] d, output logic [63:0] q);
  logic [4095:0] wide = 0; logic ck; logic [63:0] a = 0, b = 0, c = 0, e_ = 0; logic [2:0] f = 0;
  assign ck = clk;
  always_ff @(posedge ck) begin a <= a + d; b <= a ^ {b[62:0], b[63]}; end
  always_ff @(posedge clk) begin f[0] <= d[N % 64]; if (d[5:0] == 6'(N)) begin e_ <= d; wide <= {wide[4031:0], d}; end end
  always_ff @(posedge clk) begin f[1] <= f[0] ^ d[1]; if (d[N % 60 +: 3] == 0) c <= c ^ d; end
  always_ff @(negedge clk) f[2] <= f[1];
  assign q = a ^ {b[31:0], b[63:32]} ^ c ^ e_ ^ wide[4095:4032] ^ wide[127:64] ^ 64'(f);
endmodule
interface i_dut;
  e0_t r2 [32] = '{default:e0_t'(2'h3)};
  s0_t r3 = '0;
  e0_t r4 = E0_2;
endinterface
module dut #(parameter int W = 70) (input logic clk, input logic rst_n, input logic clk2,
  input logic signed [1:0] in0, input e0_t in1, input s1_t in2,
  output logic signed [64:2] o0, output logic [31:0] oh);
  i_dut b1();
  logic signed [63:0] w10 [4:1] = '{default:64'sh8000000000000000};
  logic [2:0][1:0] x13;
  logic [2:0][1:0] y14;
  logic [2:0][1:0] y17;
  logic [5:0] y18;
  logic y20;
  logic y21;
  s1_t x22;
  s1_t y23;
  logic [63:0] m27, m27q [90];
  logic [63:0] m26;
  function automatic logic [16:0] fn5(input e0_t a0);
    logic [16:0] res = ((4'd0 >>> 3'h0) & (a0 << 1));
    case ({(12'h800 > 9'sd256), 1'd1}) inside
      2'b0?, 2'b11: begin
        for (int i6 = 0; i6 < 4; i6++) begin
          res = (160'({(8'h5a > 1'sd1), 1'h0, res[(32'(unsigned'(res)) % 17)], 5'h1}) >> 97);
          res[(32'(unsigned'(i6)) % 17)] = (i6 ^ ((|a0) ? 15'h5923 : 14'sd0));
          res[15:15] = ({res[14:8], (res[(32'(unsigned'(16'sh1)) % 17)] & 16'h0)} << (i6 + 3'sd7));
        end
      end
      2'b1?: begin
        res = 8'he6;
        res[(32'(unsigned'(a0)) % 4) +: 14] = (8'h1 - 8'd248);
        if ((^(7'h7f + $signed(8'shce)))) begin
          res[(32'(unsigned'(2'd0)) % 17)] = {4{(1'(res) >= (3'(3'd6) inside {3'b??0, 3'h4, 3'h4}))}};
          res[0:0] = {1'h0, 8'sd255};
          res = 1'sh0;
        end
      end
      2'b11: begin
        res[12:0] = (a0 <<< 2);
        res = (!res);
        res[11:4] = ((($onehot0(14'h2000) * ((|14'sd8192) ? 1'h0 : 10'sd512)) !=? 10'b10?0???100) + {$unsigned((32'sd665431658 ~^ 10'sd479)), ((8'sh1 != 3'd1) - (1'h1 + a0)), 6'h1});
      end
      2'b11, 2'b1?: begin
        res = ((12'sd2689 ~^ 15'd0) < (2'd2 & 11'h7ff));
        res = ((8'((32'h0 >> 5'(res))) ==? 8'b1?0?110?) - ((unsigned'(15'sd6650) inside {15'd11272, 15'b???100??0?01?0?, 15'h0, 15'h0}) + {5{a0}}));
      end
    endcase
    res = ((9'd511 != 12'd1) == 5'sh2);
    unique case (1'((((12'hfff != 0) ? 14'h0 : 12'sh0) + {4{res}})))
      1'd0: begin
        res[(32'(unsigned'(16'hb792)) % 13) +: 5] = {2{((res[(32'(unsigned'(res)) % 17)] << res) << 5'(res))}};
      end
      default: begin
        if ((|(3'h5 * 65'h10000000000000000))) begin
          res[(32'(unsigned'(8'sd255)) % 17)] = ($countones(14'd8192) <<< 27);
        end else begin
          res[0 +: 11] = '0;
          res[(32'(unsigned'(res[4:4])) % 14) +: 4] = ((^5'h1f) ? (unsigned'(a0) inside {2'b11, [2'd1:2'd1]}) : res);
          res = (((3'sh7 != 0) ? 1'(127'h5a159557e7b7473f16af755e5cf9c0bb) : ((^a0) || (a0 != 0))) | (8'({a0, 14'sd3626, 200'sh2a12d4099a100631e9165b1fd8e6a5475975d63dfaa98fd341}) ==? 8'b0?100010));
        end
        res[(32'(unsigned'(12'd223)) % 17)] = ((4'h8 >= 15'd16384) < 3'h4);
      end
    endcase
    return res;
  endfunction
  function automatic logic signed [16:0] fn7(input logic signed [0:0] a0);
    logic signed [16:0] res = ((8'h84 > in2.f1[62]) !=? 1'b1);
    begin
      automatic int i8 = 0;
      do begin
        if ((&((in2.f0 + i8) + (1'd0 ~^ in2)))) begin
          res = (in2.f0 ^ (a0 - in2));
          res[0] = $signed((((in2.f1[i8 +: 30] >> in2) | in2) ^ (res | a0)));
          res += in2;
        end else begin
          res[i8] = ($onehot(((in2.f1 ^ in2) == {in2.f1})) + ((1'((9'sd256 !=? 9'b10?010101)) inside {1'h1, 1'b?, 1'h1}) < (&{in2})));
        end
        res = (|({in2} ~^ (8'(8'(in2)) inside {8'b?01?1?1?, 8'h0})));
        case ((|in2))
          1'd0: begin
            res[11:6] = $clog2(in2.f0);
          end
          1'd1: begin
            res ^= ((in2 | i8) <<< in2.f1);
            res[9:5] = {(in2.f1[(32'(unsigned'(res)) % 160)] ~^ in2), (in2.f0[21:3] ^ in2.f1[i8]), (in2.f1[65] < in2)};
          end
          default: begin
            res = i8;
            res[2:0] = ((res[(32'(unsigned'(in2.f1[i8 +: 17])) % 7) +: 11] <= res) ^ (a0 == in2.f0[i8 +: 2]));
          end
        endcase
        i8++;
      end while (i8 < 17);
    end
    res[(32'(unsigned'(res[13:3])) % 17) +: 1] = ((in2.f1 != 0) ? ({in2.f1} ^ (in2.f1 ~^ in2.f0[(13) + 17 -: 18])) : (2'd2 ^ a0));
    res[(32'(unsigned'(in2.f0)) % 13) +: 5] = in2;
    return res;
  endfunction
  function automatic int tx9(input logic [2:0][0:0] a0);
    string s, u;
    int h = 7;
    s = $sformatf("%h", a0);
    u = s; if (u == s) s = {u, "!"};
    if (s < "5") s = {s, "<"};
    for (int i = 0; i < s.len(); i++) h = h * 31 + int'(s.getc(i));
    return h;
  endfunction
  function automatic logic [5:0] y15(input logic [5:0] a);
    for (int i = 0; i < 6; i++) y15[i] = a[5 - i];
  endfunction
  task automatic do30();
    begin
      automatic e1_t v29 = E1_0;
      b1.r3 <= (^y14[(32'(unsigned'(v29)) % 3)][1:1]);
      b1.r3 <= ((~|(x22.f1 >> 94)) | $countones((2'(b1.r3.f1) inside {2'h3, 2'b??, [2'd3:2'd3]})));
    end
    if ((((y17[(32'(unsigned'(y14[(32'(unsigned'(32'h80000000)) % 3)][in0[0:0]])) % 3)][in0[0:0]] == y17) - 32'(m26)) != 0)) begin
      case (2'(63'((y14[(32'(unsigned'(m26[(11) + 12 -: 13])) % 3)] ~^ x13[2]))))
        2'd0: begin
          b1.r3 <= y23;
          b1.r3 <= (32'((8'ha4 >= (y14 ~^ 127'sh0))) == (((x22.f0 != 0) ? (y23 + 4'h1) : (32'h0 | b1.r4)) <<< $signed(1'h0)));
        end
        2'd3: begin
          b1.r3.f2 <= e1_t'(2'({2{({((^b1.r2[m26[34:30]]) ? in1 : x13[(32'(unsigned'(w10[(m26[47:46] + 1)])) % 3)]), 13'h1c71, ((|x22.f1) ? 9'h20 : y23.f0[5 +: 11]), w10[(in0[1:0] + 1)]} <<< 12)}}));
          b1.r3 <= (1'((((|b1.r4) ? ((^11'd0) ? x13[0][0 +: 1] : y23.f1) : (x22 ^ 100'h0)) > ((16'h1 | y17[2]) >= (w10[4][1:1] > 4'sh6)))) inside {1'b?});
          b1.r3 <= ((10'sh1 > 16'hc82e) * (~|2'sd2));
        end
        default: begin
          b1.r3.f3 <= ((|15'sh0) ? (b1.r3.f1 - x13) : (1'sh1 ? 6'd32 : x13));
        end
      endcase
    end else if (((8'sh66 ^ (9'(9'h100) inside {9'd0, 9'h100})) != 0)) begin
      if ((y14[(32'(unsigned'(b1.r3.f2)) % 3)][0:0] > ((y23 != 0) ? b1.r3.f2 : x22.f1))) begin
        b1.r3.f3 <= ({{(!6'sh1), {7'd33, x13[(32'(unsigned'(5'sd5)) % 3)][m26[54:54]], y14[(32'(unsigned'(m26[m26[27:22]])) % 3)]}}, (5'shc * 13'h1000)} < $signed(((15'sd32767 - in1) == (16'h0 - x22.f0))));
        b1.r3.f0 <= (in0 >= E1_1);
        b1.r3 <= '{f0:($countones(in2.f0[18]) + (b1.r4 << 3)), f1:e1_t'(2'($signed((m26[m26[38:33]] - 6'sh1f)))), f2:E1_1, f3:{y23.f0[(32'(unsigned'(24'h800000)) % 31) +: 1], 7'h59, 14'd1}};
      end else begin
        b1.r3 <= {2{14'd13970}};
        b1.r3.f1 <= e1_t'(2'((((^(15'h1 * 8'h3)) ? ((2'h3 - 14'd16091) & 2'(m26[(32'(unsigned'(in2.f0)) % 41) +: 24])) : (14'h1 == {y23.f0, y17, 2'h2})) <<< 5'((10'shef | (in1 ^ 2'sh0))))));
      end
    end else begin
      b1.r3.f1 <= e1_t'(2'((8'(8'(($signed(b1.r2[16]) & (x22.f0 >> 5'(15'sd32767))))) inside {[8'd103:8'd188]})));
      case (5'((1'h1 ? 200'h1 : (y14[2] * y14))))
        5'd20: begin
          b1.r3 <= ((y14[1] * 4'sd0) >>> 3);
        end
        5'd10, 5'd22, 5'd23: begin
          b1.r3.f1 <= E1_0;
          b1.r3 <= '{f0:((3'h0 ~^ 10'h3df) <<< y14[1]), f1:E1_1, f2:e1_t'(2'(((y17[(32'(unsigned'(8'h80)) % 3)] & 12'h1) & (7'sh40 != y23.f0)))), f3:{160'sh659b34b2b159d64db014d96e8a2efc8120487f43, ((^m26) ? 15'd12713 : m26[46:27]), (^12'd1904)}};
          b1.r3 <= '{f0:32'd856260377, f1:E1_0, f2:e1_t'(2'(b1.r3.f1)), f3:x22.f0};
        end
        5'd16, 5'd1, 5'd19: begin
          b1.r3.f2 <= e1_t'(2'($signed(14'd16383)));
          b1.r3.f0 <= ((in0[1:0] != w10[4]) ? ((m26[m26[46:41]] ? 8'sh2f : y23) ^ ((&b1.r4) ? 10'h22e : y17[(32'(unsigned'(m26)) % 3)][in0[0:0] +: 1])) : (4'(7'd95) ^ (m26 - 9'h1ff)));
        end
        5'd9, 5'd29, 5'd6: begin
          b1.r3 <= ({w10[3], w10[(in0[1:0] + 1)][(18) + 28 -: 29]} >> (16'(14'h3ee9) != (in0 ~^ 160'h8000000000000000000000000000000000000000)));
          b1.r3.f1 <= E1_0;
          b1.r3.f1 <= e1_t'(2'(((b1.r4 <= 4'sh1) != (y17 < 33'sh1ffffffff))));
        end
        5'd31: begin
          b1.r3.f2 <= E1_0;
        end
        default: begin
          b1.r3.f1 <= e1_t'(2'((w10[3][m26[10:5]] ? (in0 | w10[2]) : (in0[1:0] & y23))));
        end
      endcase
    end
    b1.r3.f0 <= (((-(&32'd732004588)) <<< (1'd0 == 33'h0)) - (((15'h7fff != 0) && ((|x13) && (|x13[(32'(unsigned'(y14)) % 3)]))) != 3'((y17[2] ^ y14[(32'(unsigned'(w10[4])) % 3)]))));
  endtask
  e0_t kv34 = E0_1;
  localparam logic [16:0] K33 = fn5(E0_1);
  initial #1 if (K33 !== fn5(kv34)) $display("CONST %m.K33");
  always @(posedge clk) if (!((^15'd20430))) begin
    for (int i11 = 3; i11 >= 0; i11--) begin
      w10[(i11 + 1)] <= (1'(in0[0:0]) inside {[1'd1:1'd1], 1'd0});
      w10[(i11 + 1)] <= ($unsigned(9'sd470) >> 10);
      w10[(i11 + 1)][i11 +: 11] <= (~((i11 >>> in2.f0[i11 +: 6]) * $unsigned(b1.r3)));
    end
    for (int i12 = 3; i12 >= 0; i12--) begin
      w10[(i12 + 1)] <= ((8'(in2.f1) ==? 8'b0?1?11??) >>> {2{in1}});
      w10 <= '{b1.r2[i12], i12, ((b1.r4 * i12) | (E0_0 & b1.r4)), (i12 + (in1 >> E0_1))};
      w10[(in0[1:0] + 1)][(32'(unsigned'(i12)) % 64)] <= $onehot(b1.r4);
    end
    if (((((^4'h0) ? 8'shf5 : 9'sh1cc) + $countones(3'd0)) != 0)) begin
      w10 <= '{in1, '1, in2.f0, 2'h3};
      w10 <= '{b1.r3, b1.r2[18], in0[in0[0:0]], 2'd0};
      w10[(in0[1:0] + 1)][59:43] <= {((&12'h4d5) ? 9'sd126 : in2), (8'(b1.r3) ==? 8'b001?1010)};
    end
  end
  assign y17 = ~y18;
  assign y23 = x22;
  assign m27 = {24'h911316, b1.r3, x22} ^ {57'h0, t.cyc[6:0]};
  assign y14 = {<<{y15(x13)}};
  always_comb begin
    x22.f0 = {(|5'h6), 10'h100, b1.r4, {x13, 11'd584, x13[(32'(unsigned'(y17)) % 3)][0:0], y17}};
  end
  assign x13[1][0] = y17[2][y17[2][1:1]];
  for (genvar i = 0; i < 90; i++) begin : gb28
    bank #(i) u(.clk, .d(m27 * 64'(2 * i + 1)), .q(m27q[i]));
  end
  always_ff @(posedge clk2) begin
    do30();
  end
  assign o0 = (!({7'h8, 24'h800000, w10[1][(32'(unsigned'(b1.r3)) % 41) +: 24]} >>> 51));
  always_comb begin
    m26 = 0;
    foreach (m27q[i]) m26 = {m26[62:0], m26[63]} ^ m27q[i];
  end
  assign y20 = y14[1][0];
  always @(posedge clk) if ((^15'd20430)) begin
    w10[1][11:2] <= ((^in2) ? in0[in0[0:0]] : b1.r2[(32'(unsigned'(b1.r4)) % 32)]);
  end
  assign x22.f1 = (unsigned'(2'sh2) inside {2'd3});
  assign oh = 32'(b1.r3) ^ 32'(b1.r4) ^ 32'(x13) ^ 32'(y14) ^ 32'(^y17) ^ 32'(x22) ^ 32'(y23) ^ 32'(m26);
  for (genvar g31 = 0; g31 < 32; g31++) begin : gb32
    always @(posedge clk)
      if ((((^g31) ? (b1.r4 - x13) : (g31 & g31)) != 0)) b1.r2[g31] <= in1;
  end
  always @(posedge clk) begin
    b1.r4 <= b1.r4;
  end
  assign y18 = ~x13;
  always_comb begin
    x13[2] = {3'h6, ((^b1.r2[0]) ? w10[2] : in2.f0), b1.r3.f3, 1'd0};
  end
  assign x13[1][1] = 9'h100;
  assign y21 = y14[1][1];
  always_comb begin
    x13[0] = {(&b1.r2[(32'(unsigned'(y20)) % 32)]), 3'd7, (129'sh1 != 6'sh0), 24'd5929087};
  end
endmodule
module t;
  logic clk = 0, rst_n = 1, clk2 = 0;
  int cyc = 0;
  localparam int W = 70;
  logic [63:0] s0 = 64'h44e6beb5c5c91a63, s1 = 64'hcba3fd997ba83b1a;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  logic signed [1:0] in0 = 2'sd0;
  e0_t in1 = e0_t'(2'h1);
  s1_t in2 = '{f0:31'h60bc1f50, f1:'0};
  logic signed [64:2] o0;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .in2(in2), .o0(o0), .oh(oh));
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    in0 <= 2'(s0 >> 1);
    in1 <= e0_t'(2'(s0 >> 10));
    in2 <= 191'({s0 >> 19 , s1 >> 7 , s0 >> 18});
  end
  initial begin #2; forever #26 clk2 = ~clk2; end
  initial begin
    for (int k = 0; k < 60; k++) begin
      #5 clk = 1; #2 rst_n = (k % 23) != 3;
      #1 $display("%0d %h %h", cyc, {o0}, {oh}); #2 clk = 0;
      #3 $display("%0d %h %h", cyc, {o0}, {oh});
    end
    $finish;
  end
endmodule
