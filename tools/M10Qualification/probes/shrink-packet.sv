class Packet;
  rand int magnitude;
  rand int channel;
  constraint required_value { magnitude == 2; }
  // vsim:begin background
  constraint traffic { channel inside {[4:18]}; }
  // vsim:end background
endclass

module t;
  Packet p;
  real samples[2];
  initial begin
    p = new;
    p.srandom(8137);
    // vsim:begin background
    repeat (16) begin
      if (!p.randomize()) $stop;
      if (p.channel < 4 || p.channel > 18) $stop;
    end
    // vsim:end background
    if (!p.randomize() || p.magnitude != 2) $stop;
    samples[0] = -p.magnitude;
    samples[1] = 1.25;
    if (samples[0] + samples[1] != -0.75) $stop;
    $display("PACKET_CHECKED");
    $finish;
  end
endmodule
