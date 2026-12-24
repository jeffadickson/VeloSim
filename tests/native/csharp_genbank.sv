// Both the generated index and a run-time element index select storage.
// Keep the forward reference: the instance follows its consumer.
module Store;
  bit [7:0] data[5:2];
endmodule
module Fabric;
  generate
    begin : outer
      for (genvar i=1; i<=2; ++i) begin : lane
        if (i>0) begin : enabled
          Store leaf();
        end
      end
    end
  endgenerate
endmodule
module t;
  int address;
  initial begin
    address=3;
    f.outer.lane[1].enabled.leaf.data[address]=21;
    f.outer.lane[2].enabled.leaf.data[address]=32;
    if (f.outer.lane[1].enabled.leaf.data[3]!==21) $stop;
    if (f.outer.lane[2].enabled.leaf.data[3]!==32) $stop;
    if (f.outer.lane[2].enabled.leaf.data[2]!==0) $stop;
    $display("GENBANK_OK");
    $finish;
  end
  Fabric f();
endmodule
