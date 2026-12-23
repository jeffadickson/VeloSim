// VSIM-M10-QUAL-199. Unlike $urandom, $random takes a writable seed.
module t;
  int x;
  initial begin
    x=$random(3);
    $finish;
  end
endmodule
