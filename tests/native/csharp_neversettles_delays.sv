// A process that goes on without time passing
module t;
  int n = 0;
  initial begin
    #3 $display("BEFORE");
    forever begin
      #0;
      n++;
    end
  end
  initial begin
    #10 $display("UNREACHABLE");
    $finish;
  end
endmodule
