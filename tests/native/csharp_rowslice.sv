// A partial subscript preserves its remaining axis and original row identity.
interface link_if #(parameter W=1);
  logic [W-1:0] data;
endinterface
module peer(interface p[2]);
  initial begin
    #1;
    if ($bits(p[0].data)!=8 || p[0].data!=p[1].data+1) $stop;
    p[0].data=8'd50;
  end
endmodule
module t;
  link_if #(.W(8)) grid[3:2][-1:0]();
  peer x(grid[2]);
  peer y(grid[3][-1:0]);
  initial begin
    grid[2][-1].data=8'd18;
    grid[2][0].data=8'd17;
    grid[3][-1].data=8'd28;
    grid[3][0].data=8'd27;
    #2;
    if (grid[2][-1].data!=50 || grid[3][-1].data!=50) $stop;
    if (grid[2][0].data!=17 || grid[3][0].data!=27) $stop;
    $display("ROW_SLICE_OK");
    $finish;
  end
endmodule
