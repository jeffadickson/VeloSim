// A model without clocks: only delays in initial blocks. Latches see each step before its nonblocking stores.
module csharp_startlatchslot;
  logic en = 1;
  logic [7:0] d = 8'h12, now, later;
  initial now = 8'h77;
  initial later = 8'h77;
  always_latch if (en) now = d;
  always_latch if (en) later <= d + 1;
  initial en <= 0;
  initial begin
    #1 $display("%h %h", now, later);
    en <= 1;
    #1 $display("%h %h", now, later);
    d = 8'h34;
    en <= 0;
    #1 $display("%h %h", now, later);
    d = 8'h56;
    #1 $display("%h %h", now, later);
    $finish;
  end
endmodule
