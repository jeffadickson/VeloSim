// One enclosing interface, used by both loop bodies. An invented local
// scalar net would shadow the instance and disconnect the consumers.
interface bus_if #(parameter int W=1) ();
  logic [W-1:0] bits;
endinterface
module view(bus_if port, output logic [7:0] data);
  always_comb data=port.bits;
endmodule
module t;
  bus_if #(8) source();
  logic [7:0] recv[2];
  for (genvar i=0; i<2; i++) begin: stage
    view sink(.port(source), .data(recv[i]));
  end
  initial begin
    source.bits=8'h52;
    #1;
    if (recv[0]!=8'h52 || recv[1]!=8'h52) $stop;
    source.bits=8'hdb;
    #1;
    if (recv[0]!=8'hdb || recv[1]!=8'hdb) $stop;
    $display("IFACE_SCOPE_OK");
    $finish;
  end
endmodule
