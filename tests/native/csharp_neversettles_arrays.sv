// As neversettles_logic, through an array, which is not compared at first.
module t;
  logic [31:0] rows [4096];
  logic [31:0] place = 0, sum;
  logic enable = 0;
  always_comb begin
    for (int i = 0; i < 4096; i++) rows[i] = 0;
    rows[place[11:0]] = enable ? sum + 1 : 0;
  end
  assign sum = rows[7];
  initial begin
    place = 7;
    #3 $display("BEFORE");
    enable = 1;
    #3 $display("UNREACHABLE %0d", sum);
    $finish;
  end
endmodule
