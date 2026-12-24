// A pulled net joined through an output port still has one resolution.
module child_net (output t2, input d, input oe);
  tri1 t2;
  bufif1 (t2, d, oe);
endmodule
module child_port (output tri1 t3, input d, input oe);
  bufif1 (t3, d, oe);
endmodule
module t;
  bit d1, d2, oe1, oe2;
  tri0 t0;
  bufif1 (t0, d1, oe1);
  bufif1 (t0, d2, oe2);
  tri1 t1;
  bufif1 (t1, d1, oe1);
  bufif1 (t1, d2, oe2);
  tri t2;
  child_net u2 (.t2, .d(d1), .oe(oe1));
  bufif1 (t2, d2, oe2);
  tri t3;
  child_port u3 (.t3, .d(d1), .oe(oe1));
  bufif1 (t3, d2, oe2);
  initial begin
    for (int i = 0; i < 16; ++i) begin
      {d1, d2, oe1, oe2} = i;
      #1;
      if (oe1 && oe2 && d1 != d2) continue;
      if (!oe1 && !oe2) begin
        if (t0 !== 0 || t1 !== 1 || t2 !== 1 || t3 !== 1) $stop;
      end else if (oe1) begin
        if (t0 !== d1 || t1 !== d1 || t2 !== d1 || t3 !== d1) $stop;
      end else begin
        if (t0 !== d2 || t1 !== d2 || t2 !== d2 || t3 !== d2) $stop;
      end
    end
    $display("PULLS_OK");
    $finish;
  end
endmodule
