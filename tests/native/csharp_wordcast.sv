module t;
  int x;
  bit [31:0] b;
  initial begin
    x=-1385740287;
    b=32'd2563441868;
    // The cast creates a signed subexpression. Without it the other
    // operand of equality supplies an unsigned context.
    if (int'((x%5)/2)!=-1 || (b%99)/7!=2) $stop;
    if (int'((x%5)/2)==(b%99)/7) $stop;
    if ((x%5)/2!=(b%99)/7) $stop;
    $display("CAST_OK");
    $finish;
  end
endmodule
