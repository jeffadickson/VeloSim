// Distinguish caller state inherited from a base, same-named receiver
// state and receiver-first fallback to a caller-only field.
class Base;
  int limit;
endclass

class Target extends Base;
  rand int x;
  constraint positive { x > 0; }
endclass

class Caller extends Base;
  int other;
  Target child;

  function void check();
    child = new;
    child.limit = 31;
    for (int i = 1; i <= 12; i++) begin
      limit = i;
      other = i + 50;
      if (!child.randomize() with { x == local::limit; }) $stop;
      if (child.x != i) $stop;
      if (!child.randomize() with { x == limit; }) $stop;
      if (child.x != 31) $stop;
      if (!child.randomize() with { x == other; }) $stop;
      if (child.x != i + 50) $stop;
    end
    limit = -1;
    if (child.randomize() with { x == local::limit; }) $stop;
    if (child.x != 62 || child.limit != 31 || other != 62 || limit != -1) $stop;
  endfunction
endclass

module t;
  Caller caller;
  initial begin
    caller = new;
    caller.check();
    $display("CALLER_OK");
    $finish;
  end
endmodule
