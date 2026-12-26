// Ranges with a tolerance in `inside`, `case inside` and constraints (IEEE 1800-2023 11.4.13).
module csharp_tolerances;
  real r;
  int i;
  class item; rand int v; constraint c { v inside {[100 +/- 3]}; } endclass
  function automatic string kind(input int x);
    case (x) inside
      [50 +/- 5]: return "near";
      [50 +%- 40]: return "around";
      default: return "far";
    endcase
  endfunction
  initial begin
    automatic item it = new;
    automatic bit ok = 1;
    r = 1492.4;
    $display("%b %b %b %b", r inside {[1492 +/- 2]}, r inside {[1482 +/- 2]}, r inside {[1490 +%- 10]}, r inside {[1090 +%- 10]});
    i = 1493;
    $display("%b %b %b", i inside {[1492 +/- 2]}, i inside {[1482 +/- 2]}, i inside {5, [1490 +%- 10]});
    $display("%s %s %s %s %s", kind(45), kind(44), kind(30), kind(70), kind(71));
    repeat (50) begin ok &= it.randomize() == 1 && it.v >= 97 && it.v <= 103; end
    $display("%b", ok);
    $finish;
  end
endmodule
