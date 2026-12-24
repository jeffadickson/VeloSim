// VSIM-M10-QUAL-033. Outputs expose stale entries across clock edges.
module t(input bit clk, input int k, input int v,
         output int before_size, output int current, output int missing);
  always @(posedge clk) begin
    automatic int scratch[int];
    automatic int seeded[int] = '{7:v, default:k};
    before_size=scratch.size();
    scratch[k]=v;
    current=seeded[7];
    missing=seeded[8];
    seeded[7]=0;
    seeded[8]=0;
  end
endmodule
