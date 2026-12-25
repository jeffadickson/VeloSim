// A store to a part of a wide forced signal puts back the forced bits of that part only.
module t;
  logic [699:0] w, base = 0; logic [31:0] sum; int n = 0; logic [9:0] at = 0; logic [129:0] big = 130'h3_0123_4567_89ab_cdef_fedc_ba98_7654_3210;
  always_comb begin
    w = base;
    for (int i = 0; i < 20; i++) w[i * 35 +: 9] = 9'(i * 7 + n);
    w[at +: 130] = big ^ 130'(n);
    w[680 + n[4:0] -: 5] = 5'h15;
  end
  always_comb begin sum = 0; for (int i = 0; i < 700; i += 28) sum = sum * 3 + 32'(w[i +: 28]); end
  initial begin
    repeat (50) begin
      n++; at = 10'(n * 37); base = {base[660:0], 39'(n * 991)};
      case (n)
        5: force w[300:200] = {101{1'b1}};
        9: force w[64 +: 64] = 64'h5555_0000_ffff_1234;
        15: release w[250:210];
        20: release w;
        25: force w = {350{2'b10}};
        30: release w[699:20];
        40: release w;
        default: ;
      endcase
      #1 $display("%0d %h %h", n, sum, w);
    end
    $finish;
  end
endmodule
