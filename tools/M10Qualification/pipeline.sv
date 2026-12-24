// Two-state throughput probe. A synchronous RAM read feeds a registered
// multiply and accumulator. A colliding read must see the pre-write value.
module top(input bit clk, reset, we, input bit [7:0] ra, wa,
           input bit [31:0] data, output bit [31:0] rd, product, state);
  bit [31:0] mem [0:255];
  always_ff @(posedge clk) begin
    if (we) mem[wa] <= data;
    if (reset) begin
      rd <= 0;
      product <= 0;
      state <= 0;
    end else begin
      rd <= mem[ra];
      product <= rd * 32'd257;
      state <= state + product;
    end
  end
endmodule
