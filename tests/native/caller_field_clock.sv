class Item;
  rand int x;
  int own=17;
  rand int sel;
  constraint allowed { x inside {[0:31]}; sel inside {[0:2]}; }
endclass
class Caller;
  rand int requested;
  int own=29;
  Item item;
  function new(); item=new; endfunction
  function int apply();
    return item.randomize() with { x==requested; };
  endfunction
  function int shadow();
    return item.randomize() with { x==own; };
  endfunction
  function int conditional();
    return item.randomize() with { if (sel==1) x==requested; };
  endfunction
endclass
// QUAL-154. Exercise the same method on two long-lived callers.
module t(input bit clk, which, freeze, use_own, input int request,
         output int result, value_a, value_b);
  Caller a,b;
  initial begin a=new; b=new; end
  always @(posedge clk) begin
    if (which) begin
      b.requested=request;
      b.item.x.rand_mode(freeze==0);
      if (use_own) result=b.shadow();
      else result=b.apply();
    end else begin
      a.requested=request;
      a.item.x.rand_mode(freeze==0);
      if (use_own) result=a.shadow();
      else result=a.apply();
    end
    value_a=a.item.x;
    value_b=b.item.x;
  end
endmodule
