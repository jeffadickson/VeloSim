// VSIM-M10-QUAL-211. A loop-local weight needs a persistent frame.
module t;
  int count;
  initial begin
    for (int i=0; i<5; i++) begin
      fork
        randcase
          i: count++;
          1: count--;
        endcase
      join_none
    end
    #1;
    $finish;
  end
endmodule
