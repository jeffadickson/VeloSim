// Unpacked array fields occupy one full element per declared subscript.
// Exercise a crossing of the 64-bit constant boundary and nonzero bounds.
typedef struct {
  int code;
  bit flag;
  byte payload[5:2];
} packet_t;
interface config_if #(parameter packet_t P = '{29, 1'b1, '{7, -4, 0, 43}}) ();
endinterface
module verify(config_if links[2], config_if single);
  localparam packet_t copy = links[1].P;
  localparam int second = links[1].P.payload[4];
  localparam byte last = single.P.payload[2];
  initial begin
    if (copy != packet_t'{29,1'b1,'{7,-4,0,43}}) $stop;
    if (copy == packet_t'{29,1'b1,'{7,-4,1,43}}) $stop;
    if (copy.payload[5] != 7 || copy.payload[3] != 0) $stop;
    if (second != -4 || last != 43) $stop;
    if ($bits(copy) != 65 || $bits(copy.payload[4]) != 8) $stop;
    $display("RECORD_ARRAY_OK");
  end
endmodule
module t;
  config_if links[2]();
  config_if single();
  verify v(links,single);
  initial begin #1; $finish; end
endmodule
