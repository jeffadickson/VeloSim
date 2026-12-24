// The caller selects a contiguous view in declaration order. Each
// endpoint writes through the first formal to exactly one original cell.
interface link_if #(parameter W=1);
  logic [W-1:0] data;
endinterface
module peer(interface p[2]);
  initial begin
    #1;
    if ($bits(p[0].data)!=8 || p[0].data!=p[1].data+1) $stop;
    p[0].data=p[0].data+8'd40;
  end
endmodule
module t;
  link_if #(.W(8)) a[3:0]();
  link_if #(.W(8)) b[0:3]();
  for (genvar g=0; g<2; g++) begin : groups
    peer x(a[2*g+:2]);
  end
  peer y(b[0:1]);
  peer z(b[3-:2]);
  initial begin
    a[3].data=12;
    a[2].data=11;
    a[1].data=18;
    a[0].data=17;
    b[0].data=22;
    b[1].data=21;
    b[2].data=28;
    b[3].data=27;
    #2;
    if (a[3].data!=52 || a[2].data!=11 || a[1].data!=58 || a[0].data!=17) $stop;
    if (b[0].data!=62 || b[1].data!=21 || b[2].data!=68 || b[3].data!=27) $stop;
    $display("PORT_SLICE_OK");
    $finish;
  end
endmodule
