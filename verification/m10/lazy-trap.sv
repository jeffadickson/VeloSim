module t;
  logic result;
  function automatic logic trap();
    $fatal(1, "forbidden RHS");
    return 1'b1;
  endfunction
  initial begin
    result = 1'b0 && trap();
    $display("skipped=%b",result);
    result = 1'bx && trap();
    $display("unreachable");
    $finish;
  end
endmodule
