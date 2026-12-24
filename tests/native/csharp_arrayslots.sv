// Parameter slots must stay aligned when an array precedes a scalar.
// Positions are declared left-to-right with the caller's own index labels.
module sink #(parameter int a[3:1]='{3,5,7}, parameter int bias=2)(output int value);
  assign value = 10000*a[3]+100*a[2]+a[1]+bias;
endmodule
module t;
  localparam int data[8:6]='{11,13,17};
  localparam int count=23;
  int first, second, third;
  sink #(.a(data),.bias(1)) x(first);
  sink #('{count,29,31},8) y(second);
  sink z(third);
  initial begin
    #1;
    if (first!=111318 || second!=232939 || third!=30509) $stop;
    if (x.a[3]!=11 || y.a[3]!=23 || z.a[3]!=3) $stop;
    if (x.a[1]!=17 || y.a[1]!=31 || z.a[1]!=7) $stop;
    $display("ARRAY_SLOTS_OK");
    $finish;
  end
endmodule
