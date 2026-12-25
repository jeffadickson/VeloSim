// No time unit is declared here. vfe-cs --timescale 1ns/1ns gives it, also to constants that the front end works out.
module timeliterals_leaf #(parameter real R = 5ns);
  localparam time L = 3us;
  initial #1 $write(" %0.1f %0d", R, L);
endmodule

module timeliterals;
  time x = 20ns;
  parameter P = 20ns;
  int k = 20ns * 2;
  function real f(); return 7ns; endfunction
  localparam real F = f();
  timeliterals_leaf #(.R(9ns)) leaf();
  initial begin
    $write("TIMES %0d %0.1f %0d %0.1f %0.1f", x, P, k, f(), F);
    #20ns $display(" %0d %0d", $time, $time == x);
    $finish;
  end
endmodule
