module t;
  int sub_calls;

  function logic [3:0] next_sub(input logic [3:0] v);
    sub_calls = sub_calls + 1;
    return v;
  endfunction

  logic [7:0] u_base, u_exp, u_res;
  logic signed [7:0] s_base, s_exp, s_res;
  logic [3:0] x_nib, x_res;
  logic r1, r2, r2x, r3, r4;
  logic [7:0] a, b, c;
  logic [5:0] p_hi;
  logic [3:0] p_lo, p_hi4, p_lo4, p_u4;
  logic [7:0] p_pk8;
  logic [9:0] p_packed;
  logic [79:0] w_src, w_dst;

  initial begin
    // 1. IEEE 1800 Table 11-4 4-state exponentiation
    u_base = 8'd2;
    u_exp = 8'd3;
    u_res = u_base ** u_exp;
    if (u_res !== 8'd8) $stop;
    s_base = 8'sd0;
    s_exp = -8'sd1;
    s_res = s_base ** s_exp;
    if (s_res !== 8'bxxxx_xxxx) $stop;
    s_base = -8'sd1;
    s_exp = -8'sd3;
    s_res = s_base ** s_exp;
    if (s_res !== -8'sd1) $stop;
    s_base = -8'sd1;
    s_exp = -8'sd2;
    s_res = s_base ** s_exp;
    if (s_res !== 8'sd1) $stop;
    x_nib = 4'b010x;
    x_res = x_nib ** 4'd0;
    if (x_res !== 4'bxxxx) $stop;

    // 2. 4-state inside (wildcard ==?, range bounds, single-eval subject)
    sub_calls = 0;
    r1 = next_sub(4'b1010) inside { 4'b0000, [4'd1:4'd5], 4'b10?? };
    if (sub_calls !== 1 || r1 !== 1'b1) $stop;
    r2 = 4'b11x0 inside { 4'b1000, 4'b101? };
    if (r2 !== 1'b0) $stop;
    r2x = 4'b10x0 inside { 4'b1000, 4'b101? };
    if (r2x !== 1'bx) $stop;
    r3 = 4'b101x inside { 4'b1010, [4'd1:4'd3] };
    if (r3 !== 1'bx) $stop;
    r4 = 4'd4 inside { [4'd2:4'd7] };
    if (r4 !== 1'b1) $stop;

    // 3. 4-state assignment expressions and ++ propagation
    a = 8'd10;
    b = a++;
    c = ++a;
    if (b !== 8'd10 || c !== 8'd12 || a !== 8'd12) $stop;
    b = (a = 8'd7);
    if (a !== 8'd7 || b !== 8'd7) $stop;
    c = (a += 8'd3);
    if (a !== 8'd10 || c !== 8'd10) $stop;
    a = 8'b0000_00x0;
    b = a++;
    if (b !== 8'b0000_00x0 || a !== 8'bxxxx_xxxx) $stop;

    // 4. 4-state streaming {<< slice { ... }} & {>> { ... }} RHS & LHS preserving X/Z
    p_hi4 = 4'b10xz;
    p_lo4 = 4'bx10z;
    p_pk8 = {<< 4 { p_hi4, p_lo4 }};
    if (p_pk8 !== 8'bx10z_10xz) $stop;
    p_hi4 = 4'd0;
    p_lo4 = 4'd0;
    {<< 4 { p_hi4, p_lo4 }} = p_pk8;
    if (p_hi4 !== 4'b10xz || p_lo4 !== 4'bx10z) $stop;

    p_hi = 6'b10_x1z0;
    p_lo = 4'b110x;
    p_packed = {<< 4 { p_hi, p_lo }};
    if (p_packed !== 10'b110x_x1z0_10) $stop;
    p_hi = 6'd0;
    p_lo = 4'd0;
    {<< 4 { p_hi, p_lo }} = p_packed;
    if (p_hi !== 6'bz0100x || p_lo !== 4'bx111) $stop;

    {<< 3 { p_u4 }} = 5'b00001;
    if (p_u4 !== 4'b0010) $stop;
    {>> { p_u4 }} = 5'b01101;
    if (p_u4 !== 4'b0110) $stop;
    {<< 2 { p_u4 }} = 6'b1xz001;
    if (p_u4 !== 4'b01z0) $stop;

    w_src = {16'habxz, 64'h1122_3344_5566_7788};
    w_dst = {<< 8 { w_src }};
    if (w_dst[79:0] !== 80'h8877_6655_4433_2211_xzab) begin
      // Lower 16 bits of 16'habxz have byte [7:0]='hxz and [15:8]='hab
      // So 80-bit bytes 0..9 reversed byte-by-byte: 88 77 66 55 44 33 22 11 xz ab!
      $stop;
    end

    $write("WAVE227_4STATE_OK\n");
    $finish;
  end
endmodule
