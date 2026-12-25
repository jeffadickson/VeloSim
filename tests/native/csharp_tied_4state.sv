// A register that nothing drives is x, not a constant 0, and so is what depends on it. A reset that never comes leaves x too.
module t(input logic clk);
    int n = 0;
    logic [3:0] unset, reached, q;
    logic never;
    wire tied = 1'b0;
    wire [3:0] both = unset & 4'b0011, chosen = never ? 4'h5 : 4'h4;
    always @(posedge clk) begin
        if (tied) reached <= 4'h1;
        if (never) q <= 4'h2; else q <= n[3:0];
        n <= n + 1;
        if (unset !== 4'bxxxx || reached !== 4'bxxxx || both !== 4'b00xx || chosen !== 4'b010x || never !== 1'bx) $display("wrong %b %b %b %b %b", unset, reached, both, chosen, never);
        if (n > 1 && q !== n[3:0] - 4'd1) $display("wrong count %h", q);
        if (n == 10) begin $display("TIED_4STATE_OK"); $finish; end
    end
endmodule
