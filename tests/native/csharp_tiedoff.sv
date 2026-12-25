// Enables that are tied off, in other modules than the clocks and latches behind them. What can never change is found
// before the model runs. What looks similar but does change has to stay.
module latch_bit(input logic en, d, clk, output logic q);
    always @(en or d or clk) if (en & clk) q <= d;
endmodule
module clock_gate(input logic clk, en, test, output logic g);
    logic l;
    always @(clk or en or test) if (!clk) l <= en | test;
    assign g = clk & l;
endmodule
module unit #(parameter bit ON = 0) (input logic clk, tie, input logic [7:0] d, output logic [7:0] q, r, output logic [3:0] c);
    wire dead_en = tie & ON;
    wire dead_g;
    clock_gate gate(clk, dead_en, 1'b0, dead_g);
    for (genvar i = 0; i < 8; ++i) latch_bit bit_(dead_en, d[i], clk, q[i]);
    always @(posedge dead_g) r <= d;
    always @(posedge clk) if (dead_en) c <= c + 1;
endmodule
module live #(parameter bit ON = 1) (input logic clk, tie, input logic [7:0] d, output logic [7:0] q, output logic [3:0] n, output logic ones);
    wire g;
    clock_gate gate(clk, tie & ON, 1'b0, g);
    always @(posedge g) q <= d;
    // Zero until it counts, one after the first clock, and a flag that only its own value keeps
    logic seen = 0;
    always @(posedge clk) begin
        if (!seen | (n == 4'hf)) n <= 4'd1;
        else n <= n + 1;
        seen <= 1'b1;
        if (n == 4'd9) ones <= ~ones;
    end
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    logic [7:0] q0, r0, q1, r1, q2;
    logic [3:0] c0, c1, n2;
    logic ones;
    int n = 0;
    unit #(0) a(clk, 1'b1, s[7:0], q0, r0, c0);
    unit #(1) b(clk, 1'b0, s[7:0], q1, r1, c1);
    live c(clk, 1'b1, s[7:0], q2, n2, ones);
    // Constants through operators: a masked vector, a shift, a comparison and a choice
    wire [7:0] masked = s[7:0] & 8'h0f;
    wire high = |(masked >> 4), never = masked == 8'h80, chosen = never ? s[0] : 1'b1;
    logic [7:0] picked;
    always_comb begin
        picked = 8'h11;
        if (never | high) picked = s[15:8];
        else if (!chosen) picked = 8'h22;
    end
    logic signed [3:0] low = -4'sd3; // A start value that stays
    always @(posedge never) low <= 4'sd1;
    always @(posedge clk) begin
        n <= n + 1;
        $display("%0d %h %h %h %h %h | %h %h %b | %h %b %b %b %0d", n, q0, r0, q1, r1, {c0, c1}, q2, n2, ones, picked, high, never, chosen, low);
        if (n == 60) begin $write("*-* All Finished *-*\n"); $finish; end
    end
endmodule
