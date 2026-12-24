// Independent delayed-reader probes. Completion requires an acknowledgement
// from every consumer, even if it could never reach its own $stop.
interface Payload #(parameter int W=8);
  localparam int Tag=W+9;
  int data;
  task automatic send(input int d); data=d; endtask
  modport reader(input data);
endinterface
module Monitor #(type T=int)(interface.reader link,output int ack);
  initial begin
    #1;
    if(link.data!=91 || link.W!=13 || link.Tag!=22 || $bits(T)!=16) $stop;
    ack=link.data+link.Tag;
  end
endmodule
module Forward(interface src,output int reply);
  Monitor #(shortint) observer(.link(src),.ack(reply));
endmodule
module Pair(input int k,interface first,input int m,interface second,output int ack);
  initial begin
    #1;
    if(first.data!=k || second.data!=m) $stop;
    ack=first.data*100+second.data;
  end
endmodule
module Mixed(interface a, Payload b, interface c,output int ack);
  initial begin
    #1;
    if(a.data!=19 || b.data!=23 || c.data!=37) $stop;
    ack=a.data+b.data+c.data;
  end
endmodule
module t;
  Payload #(13) source();
  Payload lanes[3]();
  wire [31:0] r,p,q;
  Forward f(.src(source),.reply(r));
  Pair pair(.first(lanes[2]),.k(37),.second(lanes[0]),.m(19),.ack(p));
  Mixed mixed(lanes[0],lanes[1],lanes[2],q);
  initial begin
    source.send(91);
    lanes[0].data=19;
    lanes[1].data=23;
    lanes[2].data=37;
    #2;
    if(r!==113 || p!==3719 || q!==79) $stop;
    $display("readers %0d %0d %0d",r,p,q);
    $finish;
  end
endmodule
