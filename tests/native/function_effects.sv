module t;
  typedef struct { int y; } y_t;
  function automatic int up();
    y_t y;
    ++y.y;
    return y.y;
  endfunction
  function automatic int down();
    y_t y;
    y.y--;
    return y.y;
  endfunction
  function automatic int emit();
    $display("effect");
    return 7;
  endfunction
  initial begin
    int x;
    x = up();
    $display("%0d", x);
    x = down();
    $display("%0d", x);
    x = emit();
    $display("%0d", x);
    $finish;
  end
endmodule
