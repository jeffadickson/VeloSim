// Copy by position, even when numeric bounds and directions differ.
module sink(input var int words[6:4], output int leftmost, output int rightmost);
  always_comb leftmost=words[6];
  always_comb rightmost=words[4];
endmodule
module t;
  int src[2:4]='{11,22,33};
  int reversed[9:7], shifted[5:7], restored[0:2];
  int leftmost, rightmost;
  sink check_port(src,leftmost,rightmost);
  initial begin
    reversed=src;
    shifted=src;
    restored=reversed;
    if (reversed[9]!=11 || reversed[8]!=22 || reversed[7]!=33) $stop;
    if (shifted[5]!=11 || shifted[7]!=33 || restored[0]!=11 || restored[2]!=33) $stop;
    if (src[2]!=11 || src[4]!=33) $stop;
    #1;
    if (leftmost!=11 || rightmost!=33) $stop;
    src[2]=44;
    #1;
    if (leftmost!=44 || rightmost!=33 || reversed[9]!=11) $stop;
    // Exhaust all triples of three-bit values. This also catches a
    // mistaken reversal on a same-direction copy with shifted bounds.
    for (int value=0; value<512; value++) begin
      src[2]=value & 7;
      src[3]=(value >> 3) & 7;
      src[4]=(value >> 6) & 7;
      reversed=src;
      shifted=src;
      restored=reversed;
      if (reversed[9]!=src[2] || reversed[8]!=src[3] || reversed[7]!=src[4]) $stop;
      if (shifted[5]!=src[2] || shifted[6]!=src[3] || shifted[7]!=src[4]) $stop;
      if (restored[0]!=src[2] || restored[1]!=src[3] || restored[2]!=src[4]) $stop;
    end
    $display("POSITIONAL_COPY_OK");
    $finish;
  end
endmodule
