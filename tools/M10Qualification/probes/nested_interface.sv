`timescale 1ns/1ps
interface channel;
int data;
endinterface
interface bus;
channel nested();
endinterface
module accessor(bus b);
task put(); b.nested.data = 11; endtask
endmodule
module top;
bus b(); accessor a(b);
initial begin a.put(); $display("value=%0d bits=%0d", b.nested.data, $bits(a.b.nested.data)); $finish; end
endmodule
