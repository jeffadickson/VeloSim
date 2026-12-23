// A fixed array result has a shape even when used as a constant parameter.
// An actual call must write every element before publishing the result.
module t;
  localparam int n=5;
  typedef logic [3:0] lanes[n-1:0];
  parameter lanes p=indices();
  function automatic lanes indices();
    for(int k=0;k<n;k++) indices[k]=k+5;
  endfunction
  lanes a;
  logic [3:0] b[2:6];
  initial begin
    a=indices();
    b=indices();
    if (a[0]!=5 || a[4]!=9 || a[2]!=7) $stop;
    if (b[2]!=9 || b[4]!=7 || b[6]!=5) $stop;
    if (p[0]!=5 || p[3]!=8 || p[4]!=9) $stop;
    $display("ALIAS_RETURN_OK");
    $finish;
  end
endmodule
