// A function whose body is in a module, called through another module's import,
// and a tristate net array with several drivers on each element.
interface channel;
  extern function int scale(input int value);
  extern task tick(input int amount);
  modport provider(export scale, export tick);
  modport user(import scale, import tick);
endinterface
module provider #(parameter int FACTOR = 2) (channel.provider link);
  int calls = 0;
  function int link.scale(input int value);
    calls++;
    scale = value * FACTOR;
  endfunction
  task link.tick(input int amount);
    #1 calls += amount;
  endtask
endmodule
module user(channel.user link, output int result);
  initial begin
    result = link.scale(7);
    link.tick(4);
    result += link.scale(1);
  end
endmodule
module driver(input logic enable, input logic value, inout wire pin);
  assign pin = enable ? value : 1'bz;
endmodule
module t;
  channel a();
  channel b();
  int first, second;
  provider #(3) pa(a);
  provider #(5) pb(b);
  user ua(a, first);
  user ub(b, second);
  tri pins [3:0];
  logic [3:0] enable = 4'b0011, value = 4'b0101;
  for (genvar i = 0; i < 4; i++) begin : g
    driver low(enable[i], value[i], pins[i]);
    driver high(!enable[i], !value[i], pins[i]);
  end
  initial begin
    #2;
    if (first != 24 || second != 40 || pa.calls != 6 || pb.calls != 6) $fatal(1, "export %0d %0d %0d", first, second, pa.calls);
    if ({pins[3], pins[2], pins[1], pins[0]} !== 4'b1001) $fatal(1, "pins");
    $display("MODPORT_EXPORT_OK");
    $finish;
  end
endmodule
