// Matching fixed formals retain the descending index. A dynamic
// formal starts at zero and receives the leftmost actual element.
module t;
  typedef int values_t[2:0];
  localparam int data[2:0]='{8,13,29};
  localparam int fixed_sums[2:0]=scan(data,3);
  localparam int dynamic_sums[2:0]=scan_dyn(data,3);
  function automatic values_t scan(int s[2:0],int n);
    int total=0;
    for(int i=0;i<n;i++) begin
      total=total+s[i];
      scan[i]=total;
    end
  endfunction
  function automatic values_t scan_dyn(int s[],int n);
    int total=0;
    for(int i=0;i<n;i++) begin
      total=total+s[i];
      scan_dyn[i]=total;
    end
  endfunction
  initial begin
    if (fixed_sums[0]!=29 || fixed_sums[1]!=42 || fixed_sums[2]!=50) $stop;
    if (dynamic_sums[0]!=8 || dynamic_sums[1]!=21 || dynamic_sums[2]!=50) $stop;
    if (data[2]!=8 || data[0]!=29) $stop;
    $display("ARRAY_FOLD_OK");
    $finish;
  end
endmodule
