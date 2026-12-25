// Enables and clocks that would never change, but for a force, a procedural assignment and their releases.
module unit(input logic clk, tie, input logic [7:0] d, output logic [7:0] q, r, output logic [3:0] mode);
    wire en = tie & 1'b0;
    logic held = 0; // Without another store
    wire gated = clk & held;
    always @(posedge clk) if (en) q <= d;
    always @(posedge gated) r <= d;
    always_comb mode = {2'b10, held, en};
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    int n = 0;
    logic [7:0] q, r, q2, r2;
    logic [3:0] mode, mode2;
    unit a(clk, 1'b1, s[7:0], q, r, mode);
    unit b(clk, 1'b1, s[7:0], q2, r2, mode2);
    always @(posedge clk) begin
        n <= n + 1;
        $display("%0d %h %h %b | %h %h %b", n, q, r, mode, q2, r2, mode2);
        if (n == 5) force a.en = 1'b1;
        if (n == 9) release a.en;
        if (n == 12) force a.held = 1'b1;
        if (n == 16) begin release a.held; a.held = 0; end
        if (n == 30) $finish;
    end
endmodule
