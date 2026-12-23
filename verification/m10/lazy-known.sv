// VSIM-M10-QUAL-023. Common known inputs for both modes and Verilator.
module t;
  int calls;
  logic result;
  function automatic logic tick(input logic v);
    calls = calls + 1;
    return v;
  endfunction
  initial begin
    calls=0;
    result=1'b0 && tick(1);
    $display("%0d %b", calls, result);
    result=1'b1 || tick(0);
    $display("%0d %b", calls, result);
    result=1'b1 ? tick(1) : tick(0);
    $display("%0d %b", calls, result);
    result=1'b0 ? tick(1) : tick(0);
    $display("%0d %b", calls, result);
    result=1'b1 && tick(1);
    $display("%0d %b", calls, result);
    result=1'b0 || tick(0);
    $display("%0d %b", calls, result);
    $finish;
  end
endmodule
