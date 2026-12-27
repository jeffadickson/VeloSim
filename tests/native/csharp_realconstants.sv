// Real constants of packages, classes and the compilation unit, and constants whose type is a name for real.
package real_values;
  typedef real number;
  typedef shortreal small_number;
  localparam number A = 1.25;
  localparam small_number SMALL = 0.1;
  class holder;
    localparam real B = 2.5;
  endclass
endpackage
package more_values;
  import real_values::*;
  localparam real TWICE = A * 2;
  localparam real NEXT = real_values::A + 1;
endpackage
localparam real UNIT = 0.75;

module realconstants_leaf #(parameter real_values::number G = 0.5, real_values::number H = 2) ();
  initial #1 $display("%f %f", G, H);
endmodule

module csharp_realconstants;
  import more_values::*;
  import real_values::A;
  localparam real C = real_values::A * 2;
  localparam real D = TWICE + UNIT;
  localparam real E = real_values::holder::B * 2;
  localparam int I = int'(A * 4);
  localparam int N = $rtoi(NEXT * 4);
  localparam real_values::number THIRD = 1.0 / 3, DIVIDED = 7 / 2;
  localparam shortreal S = 0.1;
  logic [N-1:0] sized;
  function automatic real_values::number half(real_values::number v);
    return v / 2;
  endfunction
  localparam real_values::number HALF = half(5);
  realconstants_leaf #(real_values::A) one ();
  realconstants_leaf #(.H(TWICE * 2)) two ();
  if (A > 1.0) initial #2 $display("larger");
  if (A > 1.5) initial #2 $display("wrong");
  initial begin
    $display("%f %f %f %0d", C, D, E, I);
    $display("%0d %0d %f %f %f", N, $bits(sized), THIRD, DIVIDED, HALF);
    $display("%b %b", S == 0.1, real'(real_values::SMALL) == 0.1);
    begin
      real A;
      A = 3.5;
      $display("%f %f", A * 2, real_values::A * 2);
    end
    #3 $finish;
  end
endmodule
