// Elaboration calls use independent frames. Compare array contents in
// declaration order even when the two arrays use different index labels.
module t;
  typedef int row[2:0];
  localparam int data[2:0]='{5,7,3};
  function static row sums;
    int acc=0;
    for(int i=0;i<3;i++) begin
      acc=acc+data[i];
      sums[i]=acc;
    end
  endfunction
  localparam int a[2:0]=sums();
  localparam int b[2:0]=sums();
  localparam int expected[4:6]='{15,10,3};
  localparam int changed[4:6]='{15,11,3};
  localparam bit same=(a==expected);
  initial begin
    if (!same || a!=b || a!==expected || a===changed || !(b!=changed)) $stop;
    if (a[2]!=15 || a[1]!=10 || b[0]!=3) $stop;
    $display("STATIC_ROWS_OK");
    $finish;
  end
endmodule
