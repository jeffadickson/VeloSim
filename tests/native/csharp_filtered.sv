// VSIM-M10-QUAL-168. There are two integers strictly between the
// endpoints iff hi - lo >= 3. Both properties must commit together.
class Pair;
  rand int x, y;
  int lo = 100;
  int hi = -100;
endclass

function automatic int choose(Pair p, int lo, int hi);
  return p.randomize() with (x, y) { x > lo; y < hi; x < y; };
endfunction

module t;
  Pair p;
  int accepted, rejected;
  initial begin
    p = new;
    for (int a = -5; a < 5; a++) begin
      for (int b = -5; b < 5; b++) begin
        p.x = 97;
        p.y = 98;
        if (choose(p, a, b)) begin
          if (b-a < 3 || p.x <= a || p.y >= b || p.x >= p.y) $stop;
          accepted++;
        end else begin
          if (b-a >= 3 || p.x != 97 || p.y != 98) $stop;
          rejected++;
        end
      end
    end
    if (accepted != 28 || rejected != 72) $stop;
    if (p.lo != 100 || p.hi != -100) $stop;
    $display("FILTERED_OK");
    $finish;
  end
endmodule
