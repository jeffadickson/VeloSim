`timescale 1ns/1ps
interface bus;
int value;
modport rw (inout value);
endinterface
module writer(bus.rw b);
task put(); b.value = 7; endtask
endmodule
module top;
bus b(); writer w(b);
initial begin w.put(); $display("value=%0d bits=%0d", b.value, $bits(w.b.value)); $finish; end
endmodule
