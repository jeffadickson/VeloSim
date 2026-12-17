interface Channel #(parameter W=8);
  logic [W-1:0] din,dout;
  modport view(input .src(din),output .dst(dout));
endinterface
module leaf(Channel.view p);
  assign p.dst = p.src ^ '1;
endmodule
module relay(Channel.view q);
  leaf u(q);
endmodule
module t;
  Channel #(.W(12)) bus();
  relay r(bus.view);
  initial begin
    bus.din=12'h5e1;
    #1;
    if (bus.dout!=12'ha1e) $stop;
    bus.din=12'hcc7;
    #1;
    if (bus.dout!=12'h338) $stop;
    $display("MODPORTALIAS_OK");
    $finish;
  end
endmodule
