// Delay termination until the generic consumer itself has reported.
interface link_if #(parameter int W=4) ();
  localparam int CAP = W+2;
  logic [W-1:0] data;
  modport observe(input data);
endinterface
module consumer #(parameter type T=int) (interface plain, interface.observe limited);
  initial begin
    #1;
    if (plain.W!=13) $stop;
    if (plain.data!=13'h1abc) $stop;
    if (limited.CAP!=9) $stop;
    if (limited.data!=7'h56) $stop;
    if ($bits(plain.data)!=13 || $bits(limited.data)!=7) $stop;
    $display("DELAYED_IF_OK");
  end
endmodule
module t;
  link_if #(13) p();
  link_if #(7) q();
  consumer #(string) verify(p,q);
  initial begin
    p.data=13'h1abc;
    q.data=7'h56;
    #2;
    $finish;
  end
endmodule
