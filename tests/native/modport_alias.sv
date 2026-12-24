interface Bus #(parameter W=4);
  logic [W-1:0] source, sink;
  modport view(input .read_data(source), output .write_data(sink));
endinterface
module Leaf(Bus.view p);
  assign p.write_data = p.read_data ^ 8'h5a;
endmodule
module Relay(Bus.view link);
  Leaf child(link);
endmodule
interface Window;
  logic [2:17] raw;
  logic [7:0] result;
  modport tap(input .d(raw[2:9]), output .q(result));
endinterface
module Capture(Window.tap bus);
  assign bus.q = ~bus.d;
endmodule
module t;
  Window w();
  Capture capture(w);
  Bus #(8) b();
  Relay relay(b);
  initial begin
    w.raw = 16'habcd;
    b.source = 8'ha5;
    #1;
    if (b.sink !== 8'hff) $fatal;
    if (w.result !== 8'h54) $fatal;
    w.raw = 16'h1245;
    b.source = 8'h6d;
    #1;
    if (b.sink !== 8'h37) $fatal;
    if (w.result !== 8'hed) $fatal;
    $display("alias %0h %0h", b.sink, w.result);
    $finish;
  end
endmodule
