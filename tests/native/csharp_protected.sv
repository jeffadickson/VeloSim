// Conflict diagnostics retain source-line identity without source text.
class OpaqueFrame;
  rand bit [7:0] private_data;
  constraint low_marker { private_data > 123; }
  constraint high_marker { private_data < 99; }
endclass
module t;
  OpaqueFrame local_packet;
  initial begin
    local_packet = new();
    if (local_packet.randomize()) $stop;
    $display("PROJECTION_OK");
    $finish;
  end
endmodule
