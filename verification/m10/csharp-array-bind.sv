// Two specializations and a default must not share an array parameter.
// Actual elements bind positionally, even across reversed or shifted axes.
module consumer #(parameter int values[2:0]='{3,5,7})(output int digest);
  assign digest=values[2]*10000+values[1]*100+values[0];
endmodule
module t;
  localparam int data[4:6]='{11,13,17};
  int a,b,c;
  consumer #(.values(data)) x(a);
  consumer #('{23,29,31}) y(b);
  consumer z(c);
  initial begin
    #1;
    if (a!=111317 || b!=232931 || c!=30507) $stop;
    $display("ARRAY_BIND_OK");
    $finish;
  end
endmodule
