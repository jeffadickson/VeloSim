// random design, seed 88200140
typedef enum logic [3:0] {E0_0 = 4'h9, E0_1 = 4'h1, E0_2 = 4'hd, E0_3 = 4'h6} e0_t;
typedef enum logic [1:0] {E1_0 = 2'h2, E1_1 = 2'h1, E1_2 = 2'h0, E1_3 = 2'h3} e1_t;
typedef struct packed {e1_t f0; e0_t f1; logic [15:0] f2;} s0_t;
typedef struct packed {logic [87:0] hi; logic signed [39:0] lo;} h0_t;
typedef union packed {logic [7:0][15:0] m0; h0_t m1; logic [127:0] m2;} n0_t;
typedef struct {h0_t f0; logic [4:0] f1;} u0_t;
import "DPI-C" pure function int c_mix(input int a0, input int a1);
import "DPI-C" function byte c_byte(input byte a0);
import "DPI-C" function shortint c_short(input shortint a0, input byte unsigned a1);
import "DPI-C" function longint c_long(input longint a0, input int a1);
import "DPI-C" function bit c_parity(input bit [69:0] a0);
import "DPI-C" function void c_next(input bit [99:0] a0, output bit [99:0] z);
import "DPI-C" function void c_not(input logic [39:0] a0, output logic [39:0] z);
import "DPI-C" function int c_text(input string a);
import "DPI-C" function void c_reverse(input int a[], output int z[]);
module m0 #(parameter int W = 8, parameter logic [4:0] M0 = 5'b?10??) (input logic clk, input logic rst_n, input logic clk2,
  input logic in0, input n0_t in1, input u0_t in2,
  output u0_t o0, output logic [31:0] oh);
  e0_t [0:4] r2 [100] = '{default:20'h80000};
  s0_t r3 = '{f0:E1_0, f1:E0_2, f2:'0};
  int ac6 = 0, ac6_n = 0, ac6_c = 0;
  logic k8;
  h0_t k9 = 128'h2d261afc0e6013838e89207ab7894994;
  int z4 = '0;
  e1_t [2:0] z5 = 6'h20;
  logic [11:0] y10, y11;
  logic [0:0] y12;
  logic [11:0] x13;
  n0_t w16;
  logic rs = 1;
  wire arst;
  task automatic tk7(input e1_t a0, input n0_t a1, input h0_t a2, inout e0_t [3:0] z);
    z = (^7'h67);
    z[3] = e0_t'(4'({((&5'h17) ? z[(32'(unsigned'(128'h80000000000000000000000000000000)) % 4)] : a2), ((&4'h1) ? 1'h1 : 16'shbe2c)}));
    case (((4'he >>> 4) << 5'(11'h3cb)))
      4'd6: begin
        z[3] = E0_1;
        if ((&{z, 1'd1})) begin
          z = (-(z + a0));
        end
      end
    endcase
  endtask
  task automatic do24();
    r2[99][(32'(unsigned'(8'hff)) % 5)] <= E0_3;
    for (int i17 = 0; i17 < 3; i17++) begin
      foreach (r2[i18]) begin
        r2 <= r2;
      end
      begin
        automatic int i19 = 0;
        repeat (100) begin
          r2[i19][4] <= E0_1;
          r2 <= r2;
          i19++;
        end
      end
    end
    casez (2'({2{(32'h80000000 << 25)}}))
      2'b?0, 2'b11: begin
        r3 <= {8'sh39, k8, (x13[(32'(unsigned'(z5[0])) % 6) +: 7] >= z4)};
        r2 <= '{default:{(z4 == 10'h1), 2'h2}};
      end
      2'b00: begin
        begin
          automatic int i20 = 0;
          repeat (4) begin
            r2[i20] <= (1'h1 > z5[(32'(unsigned'(i20)) % 3)]);
            i20++;
          end
        end
        foreach (r2[i21]) begin
          r2[i21] <= (in0 ? $countones(i21) : (z5[1] ~^ z5[(32'(unsigned'(in1.m0)) % 3)]));
        end
        if ((&(-(k9 + z5)))) begin
          r2 <= '{default:(in0 ~^ 6'sh0)};
          r3.f2 <= '0;
          r3.f1 <= e0_t'(4'((~^k8)));
        end else if ((&((13'h1 & z4) - (k8 / (63'h4000000000000000 | 63'd1))))) begin
          r2 <= '{default:(~|4'd4)};
          r3.f0 <= e1_t'(2'(((8'd128 + z4) > (8'(8'(k9)) inside {8'b01???110, 8'd128, 8'b?110????, 8'b10??0?1?}))));
        end
      end
      2'b11: begin
        r3.f1 <= E0_1;
        foreach (r2[i22]) begin
          r2 <= r2;
        end
      end
      2'b?0: begin
        r2[(32'(unsigned'(3'h0)) % 100)] <= ((k8 > x13) ? (6'h1 | 3'(E0_2)) : ((in1.m1.hi >> 29) >>> in0));
        if (($signed(w16) >= $signed(14'd13830))) begin
          r2[(32'(unsigned'(x13)) % 100)][(32'(unsigned'(r2[(32'(unsigned'(w16)) % 100)][(32'(unsigned'(x13)) % 5)])) % 5)] <= E0_1;
        end else if (((5'd3 & ((^x13) ? 2'd2 : x13[4:3])) != 0)) begin
          r3 <= (4'(((r2[(32'(unsigned'(5'h1)) % 100)][(32'(unsigned'(32'hffffffff)) % 5)] - 3'h6) ^ (~&15'sh58f3))) inside {4'b??00, 4'h9});
          r2[53][(32'(unsigned'(14'h987)) % 5)] <= e0_t'(4'((1'(12'hfff) * (9'h0 <<< 5))));
        end else begin
          r2[15] <= ((w16 != 0) ? in2.f1 : (11'sh1 & 11'h1));
        end
        unique case (5'({4{(k9.hi[61] ? z4 : 5'h10)}}))
          5'd18, 5'd20: begin
            r2[56] <= (9'h195 << 8);
            r3 <= ((&x13) ? 9'h1 : z4);
          end
          5'd2, 5'd3: begin
            r2[56] <= 16'sd65535;
          end
        endcase
      end
      default: begin
        unique case (5'(((6'd42 != 12'd0) & (16'sh8000 << 5'(17'hbd6a)))))
          5'd18: begin
            r2 <= r2;
            r3 <= {2{((&(x13 >> 11)) ? ((17'sd67391 ^ E1_3) | ((^15'd16384) ? 4'd1 : 9'h12b)) : (k8 ? (16'd55398 << 11) : {3'h7}))}};
          end
          5'd31: begin
            r2 <= r2;
            r3 <= '{f0:e1_t'(2'(k8)), f1:e0_t'(4'(k8)), f2:k9};
            r3.f0 <= e1_t'(2'(in0));
          end
          5'd22: begin
            r2[83][(32'(unsigned'(z4)) % 5)] <= e0_t'(4'($signed(6'sd39)));
            r3.f2 <= (((5'hc != (4'h1 + 16'h1)) >= 17'(in1.m2)) | (((z4 - x13) != (~&r2[(32'(unsigned'(z4)) % 100)])) / (5'h1d | 5'd1)));
          end
          5'd1, 5'd27: begin
            r2 <= '{default:14'h13d};
            r2 <= '{default:x13};
          end
          5'd14, 5'd7: begin
            r3.f2 <= (((((ac6 != 0) ? 16'hffff : 8'h0) >= ((z5 != 0) ? 1'sh0 : z5[0])) != ($signed(3'd2) & (13'h0 / (in1.m0 | 128'd1)))) * (k8 + {2'h2, k9.lo, (in0 ^ 12'sd1), (ac6 % (k8 | 1'd1))}));
          end
        endcase
      end
    endcase
    for (int i23 = 0; i23 < 3; i23++) begin
      if ((^((i23 + in1) ^ {r3, in1.m2, i23}))) begin
        r2[i23][3] <= e0_t'(4'((((&r2[(32'(unsigned'(z4)) % 100)]) ? (w16.m2 - 16'h6a15) : z5[(32'(unsigned'(ac6)) % 3)]) * (1'h1 ? (in1 >> 34) : $signed(i23)))));
      end else if ((((|in1.m0) ? w16.m2[69:32] : 7'sh49) > ((^k9.hi) ? z4 : k8))) begin
        r3.f2[5:2] <= (((i23 * r3) ~^ ((|i23) ? w16.m1.lo[i23] : i23)) > ((x13[7:0] != 0) && (^i23)));
        r2[i23] <= (k8 ? (i23 | i23) : ac6);
      end else if ((^((unsigned'(8'(z4)) inside {8'd255, 8'b?0?1111?, 8'b?1??????}) ^ {2{E1_3}}))) begin
        r3.f0 <= E1_3;
        r3.f0 <= e1_t'(2'($unsigned(z4)));
        r2 <= r2;
      end
    end
  endtask
  initial begin : pr30
    static e1_t [2:0] v28 = '0, v29 = 6'd53;
    static int n = 0;
    forever begin
      n = 0;
      do begin @(posedge clk); n++; end while (n < 2 && !((^(32'h0 + k8))));
      z5 <= ac6;
    end
  end
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) k8 <= '0; else k8 <= k8;
  initial begin
    #454;
    k9.hi[72:63] = 10'h3ff;
  end
  initial begin
    #394;
    k9 = '{hi:88'h23d1fad3330426e697e047, lo:'0};
    k9 = 128'hffffffffffffffffffffffffffffffff;
    k9.hi[80] = k9.hi[80] - 1'h1;
  end
  assign y11 = ((z4 ^ 5'h10) < (z5 & in0));
  always @(negedge clk) ac6 <= ac6_c;
  assign w16 = ((16'h8bb2 != 0) ? r3.f0 : 9'sh100);
  always_ff @(posedge clk) if (ac6_n < 9) ac6_n <= ac6_n + 1;
  initial begin : pr27
    static int v25 = '0, v26 = 32'sd1865388802;
    repeat (32) begin
      @(posedge clk);
      fork
        begin #4; v25 = (16'(z4) >>> 4); end
        begin @(negedge clk); v26 = 7'h7f; end
      join_any
      wait fork;
      z4 <= ((&k8) ~^ (unsigned'(8'(v25)) inside {[8'd48:8'd179], [8'd132:8'd250], 8'b?11??01?}));
    end
  end
  initial begin
    k9.hi <= 88'hdd61f87adc105a7d618ed7;
    k9.lo = 40'sh1;
  end
  assign y10 = 12'(1) << (((&12'(z5[(32'(unsigned'(100'h0)) % 3)])) && (|(13'sh1fff - k8))) % 12);
  assign oh = 32'(r3) ^ 32'(^ac6) ^ 32'(k8) ^ 32'(k9) ^ 32'(^z4) ^ 32'(^z5) ^ 32'(x13) ^ 32'(w16);
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) rs <= 0; else rs <= 1;
  assign o0 = in2;
  assign arst = !(rst_n && rs);
  always_ff @(posedge clk or posedge arst) begin
    if (arst) begin
      r3 <= '0;
      r2 <= '{default:20'haac30};
    end else begin
      do24();
    end
  end
  for (genvar i14 = 0; i14 < 12; i14++) begin : gb15
    assign x13[(i14 + 1) % 12] = y10[i14] ? y12 : y11[i14] ? x13[i14] : '0;
  end
  as31: assert property (@(posedge clk) ac6_n > 4 && (|(((|z5) ? x13 : 15'h18b1) ^ (k9.lo[12] >> 2))) |-> ##2 $changed((8'sd1 <<< 5'(w16.m2)))) else ac6_c = ac6_c + 1;
  assign y12 = (1'(11'h0) ^ ac6);
endmodule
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
  logic signed [0:0] r33 = 1'sh1;
endinterface
module dut #(parameter int W = 8, parameter logic [36:0] P0 = 37'h190234e6c1) (input logic clk, input logic rst_n, input logic clk2,
  input s0_t in0, input byte in1, input logic [2:0] in2, input logic signed [W-1:0] in3, input u0_t in4,
  output logic o0, output h0_t o1, output logic [31:0] oh);
  i_dut b32();
  h0_t r34 = 128'h1;
  int ac38 = 0, ac38_n = 0, ac38_c = 0;
  int ac39 = 0, ac39_n = 0, ac39_c = 0;
  int ac40 = 0, ac40_n = 0, ac40_c = 0;
  int ac41 = 0, ac41_n = 0, ac41_c = 0;
  s0_t z35 = 22'h3af621;
  e0_t [1:5] z36 = 20'd1;
  h0_t z37 = '{hi:88'h1, lo:40'shffffffffff};
  logic signed [31:0] w44;
  h0_t w47;
  u0_t q49;
  logic [31:0] q50;
  logic [63:0] m52, m52q [90];
  logic [63:0] m51;
  logic rs = 1;
  wire arst;
  task automatic tk42(input int a0, inout s0_t z);
    z = ((5'h13 ^ 12'h0) ^ (14'he5d & 16'h0));
    z.f2[0 +: 16] = {3{11'h5ca}};
  endtask
  function automatic logic [1:0] co43(input logic [6:0] a0, input logic [7:0] a1, input logic [6:0] a2);
    logic [6:0] q[$];
    logic [1:0] z = 2'h3;
    for (int i = 0; i < int'(a1[2:0]) + 1; i++) begin
      q.push_back(7'((a1 > 1'd0)));
      if (a1[i]) q.push_back(a0);
    end
    q.delete(0);
    void'(q.pop_front());
    foreach (q[i]) z = (z << 1) ^ q[i] ^ i;
    z = z ^ q.size();
    return z;
  endfunction
  task automatic do57();
    for (int i55 = 2; i55 >= 0; i55--) begin
      if ((w44 != 0)) begin
        r34 <= ac41;
        r34 <= '{hi:i55, lo:ac41};
        r34 <= ((((&ac40) ? ((^ac41) ? i55 : u48.z5) : (i55 <<< 5'(i55))) >>> 27) >= (((4'h0 != 0) ? (!i55) : ((|i55) ? q50[28:22] : b32.r33)) <<< 8));
      end else begin
        r34.lo <= ((ac39 & ac39) >>> u48.z5[(32'(unsigned'(in2[i55])) % 3)]);
        r34.lo[26:12] <= '1;
        r34.hi[i55 +: 39] <= $unsigned(m51[i55]);
      end
      r34 <= '{hi:(i55 * ((i55 <= i55) | u48.z5[i55])), lo:$onehot(((q50[19:15] + q49.f1[0:0]) < 2'sd0))};
    end
    r34.hi <= ((|u48.z4) <= (2'(u48.z5[(32'(unsigned'(12'shbbe)) % 3)]) inside {2'b?0}));
    for (int i56 = 0; i56 < 4; i56++) begin
      if ((-(u48.z4 <= w47.hi[(i56) + 3 -: 4]))) begin
        r34.hi <= (in3 << 3);
        r34.lo <= r34;
      end else if ((^(((^m51) ? 32'd2147483648 : 11'h1) <<< 5'(i56)))) begin
        r34.hi[22:14] <= {(((unsigned'(8'(i56)) inside {8'b01?1????, 8'b????01??, 8'b?01?1101, 8'b?0?00???}) | $unsigned(r34.hi[14:12])) & {2'h2, w47.lo}), $unsigned(((u48.z4 ~^ u48.z5[0]) != (b32.r33 - ac38)))};
      end else if (({3{(i56 > w44)}} != 0)) begin
        r34.hi <= ((i56 ^ i56) >= 12'(m51));
        r34 <= 128'((z35 | z35));
      end
      r34 <= ((|((|i56) ? u48.z4 : ac39)) || (^((^(P0 <<< 11)) ~^ ((i56 >>> 5'(7'sh0)) * {w47.lo, i56}))));
      casez (4'(z36))
        4'b?0?0: begin
          r34 <= 4'h8;
        end
        4'b??0?: begin
          r34 <= 9'(1'h1);
          r34.lo <= ((3'(3'd7) inside {3'h6, 3'h0, 3'h1, 3'd4}) < (-q50[i56]));
          r34.hi <= (w47 * (((P0 < w44) ^ (u48.z5[1] + q50[5:4])) * ((ac40 & i56) != (q49.f0.lo | i56))));
        end
        4'b1110, 4'b????: begin
          r34 <= '{hi:((12'((in0.f0 | 12'd0)) inside {[12'd33:12'd3488]}) == i56), lo:(((i56 | P0) + (!u48.z5)) - (unsigned'(8'((i56 & i56))) inside {8'hd3, [8'd174:8'd176]}))};
        end
        4'b0??0: begin
          r34 <= 7'sh0;
          r34 <= (z37.lo[i56] >= P0);
          r34.hi <= ((w47 >= i56) & {3{z35}});
        end
        4'b??0?: begin
          r34.hi <= u48.z4;
        end
        default: begin
          r34.lo <= ((u48.z5[(32'(unsigned'(q49.f1)) % 3)] <<< 1) <<< 0);
        end
      endcase
      if ((^$countones(i56))) break;
    end
  endtask
  for (genvar i = 0; i < 90; i++) begin : gb53
    bank #(i) u(.clk, .d(m52 * 64'(2 * i + 1)), .q(m52q[i]));
  end
  assign oh = 32'(b32.r33) ^ 32'(r34) ^ 32'(ac38) ^ 32'(ac39) ^ 32'(ac40) ^ 32'(ac41) ^ 32'(z35) ^ 32'(z36) ^ 32'(^z37) ^ 32'(w44) ^ 32'(^w47) ^ 32'(q50) ^ 32'(u48.z4) ^ 32'(u48.z5) ^ 32'(m51);
  always @(negedge clk) ac39 <= ac39_c;
  always_ff @(posedge clk or negedge rst_n) if (!rst_n) rs <= 0; else rs <= 1;
  always begin
    @(posedge clk);
    #4;
    z36 <= 6'h1c;
  end
  always_comb begin
    m51 = 0;
    foreach (m52q[i]) m51 = {m51[62:0], m51[63]} ^ m52q[i];
  end
  m0 #(.W(13), .M0(5'b?0111)) u48 (
    .clk(clk),
    .in0((22'(in0) inside {22'h1, 22'b0??0?01?0?00??100?1??1, 22'h200000, [22'd1275719:22'd2383184]})),
    .rst_n(rst_n),
    .oh(q50),
    .o0(q49),
    .in2('{f0:'{hi:in3[4], lo:P0}, f1:(7'h7f >>> 7)}),
    .clk2(clk2),
    .in1(((10'd851 + 5'h8) == (1'h1 | z36))));
  initial begin : pr60
    static s0_t v58 = '{f0:E1_0, f1:e0_t'(4'hf), f2:16'h8000}, v59 = 22'h200000;
    repeat (30) begin
      @(posedge clk);
      fork
        begin @(negedge clk); v59 = ({z35, w44, 10'd0} != (1'd1 <= ac40)); end
        begin #4; v58 = (((6'd37 != 0) ? ac40 : 2'h1) * ((&in1) ? 1'h0 : 11'd2047)); end
      join_none
      wait fork;
      z35 <= $countones((q50 ^ q50));
    end
  end
  always_ff @(posedge clk) if (ac41_n < 9) ac41_n <= ac41_n + 1;
  always @(negedge clk) ac38 <= ac38_c;
  always @(negedge clk) ac41 <= ac41_c;
  assign o0 = ({in1, 2'h3} > ((&66'h3ffffffffffffffff) ~^ (m51[29] - 7'h7f)));
  always_ff @(posedge clk) begin
    as69: assert (((~&u48.z5) !=? 1'b0)) ac40_c <= ac40_c + 2;else ac40_c <= ac40_c + 1;
  end
  as67: assert property (as67_p) else ac38_c = ac38_c + 1;
  property as67_p;
    @(posedge clk) ac38_n > 4 && (^{E0_1, (14'sh18dc + ac39), ((^in0) ? in4.f0.lo : w47.lo)}) |=> (((4'd15 ^ 5'sh1a) & (2'(2'd2) inside {2'b00})) != 0);
  endproperty
  initial begin
    #64;
    u48.k9.hi = 88'h0;
    #160;
    u48.k9.hi = u48.k9.hi + 88'hef85a35d75b3d5f6323494;
    #180;
    u48.k9 = 128'h8b67f43df15e2056cd56769a1ce56c0a;
    u48.k9.hi[76:76] = u48.k9.hi[76:76] + 1'd1;
    u48.k9.lo[37:26] = u48.k9.lo[37:26] + 12'd2048;
  end
  if (W >= 12) begin : gb45
    assign w44 = (((((ac41 * ac39) != 0) ? (1'((E1_0 < 5'd0)) inside {1'b?, [1'd1:1'd1]}) : $signed(ac39)) <= in2) & co43(((b32.r33 - ac40) & 4'h8), (z36[((32'(unsigned'(32'h80000000)) % 5) + 1)] + (ac41 > in3)), ((6'sd63 ==? 6'b111010) >>> 0)));
  end else begin : gb46
    always_comb w44 = '0;
  end
  assign arst = !(rst_n && rs);
  as70: assert property (@(posedge clk) not (ac41_n > 4 && $rose((^(8'shff ^ 1'sd1))))) else ac41_c = ac41_c + 1;
  assign o1 = (((-7'h0) + (ac39 ~^ 15'sh0)) - ((ac41 < 4'd0) == $signed(in4.f1[0:0])));
  always @(negedge clk) ac40 <= ac40_c;
  always_ff @(posedge clk) begin
    as68: assert (((q49.f0 == E0_2) >> 5'(w47.hi))) ac39_c <= ac39_c + 2;else ac39_c <= ac39_c + 1;
  end
  assign w47 = ((3'd4 & ac39) ^ z37.hi);
  assign m52 = (q49.f1[0 +: 4] * 3'sh0) ^ {57'h0, t.cyc[6:0]};
  always @(negedge clk or negedge rst_n) begin
    if (!rst_n) begin
      b32.r33 <= 1'sh1;
    end else begin
      for (int i54 = 0; i54 < 3; i54++) begin
        b32.r33 <= (i54 <<< i54);
      end
    end
  end
  always_ff @(posedge clk) if (ac38_n < 9) ac38_n <= ac38_n + 1;
  always_ff @(posedge clk or posedge arst) begin
    if (arst) begin
      r34 <= '{hi:88'h1, lo:40'sh355a148aad};
    end else begin
      do57();
    end
  end
  initial forever begin
    @(posedge clk);
    #4;
    z37 = '{hi:{16'h1, u48.z4, ((&z35.f1) ? q49.f1 : 11'h440), 2'h3}, lo:$clog2(q49.f1)};
  end
endmodule
module t;
  logic clk = 0, rst_n = 1, clk2 = 0;
  int cyc = 0;
  localparam int W = 8;
  logic [63:0] s0 = 64'hac3da8d451a12fdb, s1 = 64'h1a15cb1d49928fa3;
  function automatic logic [63:0] nx(input logic [63:0] v);
    v ^= v << 13; v ^= v >> 7; v ^= v << 17; return v;
  endfunction
  s0_t in0 = '{f0:E1_2, f1:E0_3, f2:16'hffff};
  byte in1 = 8'sh1;
  logic [2:0] in2 = 3'd7;
  logic signed [W-1:0] in3 = '0;
  u0_t in4 = '{'0, 5'h1c};
  logic o0;
  h0_t o1;
  logic [31:0] oh;
  dut dut(.clk(clk), .rst_n(rst_n), .clk2(clk2), .in0(in0), .in1(in1), .in2(in2), .in3(in3), .in4(in4), .o0(o0), .o1(o1), .oh(oh));
  always @(posedge clk) begin
    s0 <= nx(s0); s1 <= nx(s1 + 64'd1); cyc <= cyc + 1;
    if (s1[1 +: 2] == 0) in0 <= 22'(s0 >> 1);
    in1 <= 8'(s0 >> 10);
    if (s1[19 +: 2] == 0) in2 <= 3'(s0 >> 19);
    in3 <= 8'(s0 >> 5);
    if (s1[37 +: 2] == 0) in4.f0 <= 128'({s0 >> 14 , s1 >> 2});
    in4.f1 <= 5'(s0 >> 21);
    $display("%0d %h %h %h", cyc, {o0}, {o1}, {oh});
    if (cyc == 60) $finish;
  end
  always #5 clk = ~clk;
  initial begin #12 rst_n = 0; #10 rst_n = 1; #200 rst_n = 0; #20 rst_n = 1; end
endmodule
