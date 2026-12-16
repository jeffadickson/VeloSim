// Receiver identity, operand order and both task inputs must survive
// elaboration. A single operand or a swapped pair changes the result.
interface Bus;
  int saved;
  function automatic int join_values(input int a,input int b);
    return 10*a+b;
  endfunction
  task automatic save(input int x,input int y);
    saved=100*x+y;
  endtask
endinterface
module sink(interface p);
  initial begin
    if (p.join_values(4,7)!=47) $stop;
    p.save(5,2);
    if (p.saved!=502) $stop;
    $display("PAIR_OK");
    $finish;
  end
endmodule
module t;
  Bus bus();
  sink s(bus);
endmodule
