// Logic that never settles ends the run with an error. The rest of the time step would be wrong.
module t;
  logic a, enable = 0;
  assign a = ~(a & enable);
  initial begin
    #3 $display("BEFORE");
    enable = 1;
    #3 $display("UNREACHABLE %b", a);
    $finish;
  end
endmodule
