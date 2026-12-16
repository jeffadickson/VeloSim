// Narrowing the map key would collapse the two distinct entries.
module t;
  int dest[byte];
  int src[int];
  initial begin
    src[1]=4;
    src[257]=5;
    dest=src;
    $stop;
  end
endmodule
