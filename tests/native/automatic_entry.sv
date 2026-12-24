// An untaken branch cannot trigger an initializer. A loop re-enters
// the inner block each iteration. Explicit static storage initializes once.
class Counter;
  int calls;
  function int tick();
    calls++;
    return calls;
  endfunction
endclass
module t;
  Counter counter;
  int i;
  initial begin
    if (i!=0) begin
      automatic int never=counter.tick();
      $stop;
    end
    counter=new;
    for (i=1;i<=32;++i) begin
      automatic int seq=counter.tick();
      automatic int next_value=seq+1;
      static int count=0;
      count++;
      if (seq!=i || count!=i || next_value!=i+1 || counter.calls!=i) $stop;
    end
    if (counter.calls!=32) $stop;
    $display("block entry checked");
    $finish;
  end
endmodule
