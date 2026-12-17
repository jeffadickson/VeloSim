// Follow declaration order across a local enum, argument and chained calls.
module t;
  typedef enum int {Alpha=12, Beta=3, Gamma=21} Code;
  function automatic Code last_code();
    Code e;
    return e.last;
  endfunction
  function automatic Code advance(Code e);
    Code v;
    v = e.next(2);
    return v.prev().next.next;
  endfunction
  function automatic string label(Code e);
    return e.prev().name();
  endfunction
  localparam Code stop_at = last_code();
  localparam Code wrapped = advance(Beta);
  localparam string text = label(Alpha);
  initial begin
    if (stop_at != Gamma) $stop;
    if (wrapped != Beta) $stop;
    if (text != "Gamma") $stop;
    $display("ENUMFRAME_OK");
    $finish;
  end
endmodule
