`timescale 1ns/1ps
module child;
  int value = 3; parameter real HZ = 2.5;
  function int get(); return value; endfunction
endmodule
module top;
for (genvar i=0; i<2; i++) begin : g
 child c();
end
initial begin g[1].c.value = 9;
 $display("a=%0d b=%0d bits=%0d call=%0d real=%0d", g[0].c.value, g[1].c.value, $bits(g[1].c.value), g[1].c.get(), g[1].c.HZ == 2.5); $finish;
end
endmodule
