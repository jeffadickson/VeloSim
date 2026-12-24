// Only the repeat terminates. Its break cannot leave the enclosing loop.
module t;
  initial begin
    forever begin
      repeat (2) break;
    end
    $finish;
  end
endmodule
