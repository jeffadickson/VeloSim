// VSIM-M10-QUAL-023. Seeded nested short-circuit checks. Use explicit
// 32-bit wraparound so reference and test consume identical operands.
module t;
  int i, calls;
  logic [31:0] seed;
  logic [1:0] a,b,c;
  logic result;
  function automatic logic [1:0] tick(input logic [1:0] x);
    calls=calls+1;
    return x;
  endfunction
  initial begin
    seed=32'h10c023;
    for (i=0; i<1024; i++) begin
      seed=seed*32'd1664525+32'd1013904223;
      a=seed[31:30]; b=seed[29:28]; c=seed[27:26];
      if (seed[25]) a[0]=1'bx;
      if (seed[24]) b[1]=1'bz;
      if (seed[23]) c[0]=1'bz;
      calls=0;
      result=tick(a) ? (tick(b) || tick(c)) : (tick(c) && tick(b));
      $display("%b %b %b %b %0d",a,b,c,result,calls);
    end
    $finish;
  end
endmodule
