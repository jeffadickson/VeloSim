interface Bank #(parameter int Bias=0);
  int value;
  task automatic put(input int v); value=v+Bias; endtask
  function automatic int get(); return value; endfunction
  modport client(import put, get);
endinterface
module Access(interface.client port, input int d, output int ack);
  initial begin
    #1;
    port.put(d);
    ack=port.get();
  end
endmodule
module Relay(interface link, input int d, output int reply);
  Access a(.port(link),.d(d),.ack(reply));
endmodule
module t;
  Bank #(2) x(); Bank #(5) y();
  wire [31:0] a,b;
  Relay first(x,10,a); Relay second(y,20,b);
  initial begin
    #2;
    if(a!==12 || b!==25 || x.value!=12 || y.value!=25) $stop;
    $display("readback %0d %0d",a,b);
    $finish;
  end
endmodule
