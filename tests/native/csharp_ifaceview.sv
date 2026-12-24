// A modport denotes a view of the original storage. A plain generate
// region introduces no additional instance or scope for declarations.
interface lanes #(parameter int W=2)(input logic ready);
  generate
    logic [W-1:0] value;
  endgenerate
  logic [W-1:0] echo;
  modport observe(input ready, value, output echo);
endinterface
module pipe(lanes.observe bus);
  always_comb bus.echo = bus.ready ? bus.value : '0;
endmodule
module t;
  logic ready;
  lanes #(5) a(ready);
  lanes #(9) b(ready);
  pipe p(a);
  pipe q(b);
  initial begin
    ready=0;
    a.value=5'h17;
    b.value=9'h1a5;
    #1;
    if ($bits(a.observe.value)!=5 || $bits(b.observe.value)!=9) $stop;
    if (a.echo!=0 || b.echo!=0) $stop;
    ready=1;
    #1;
    if (a.echo!=5'h17 || b.echo!=9'h1a5) $stop;
    if (a.observe.echo!=a.value || b.observe.echo!=b.value) $stop;
    $display("IFACE_VIEW_OK");
    $finish;
  end
endmodule
