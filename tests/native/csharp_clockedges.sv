// Many clocks, of which few move at a time. A model reads a clock only when something behind it was written, and copies
// only the blocks of registers that changed.
module gate(input logic clk, en, output logic g);
    logic l;
    always_latch if (!clk) l = en;
    assign g = clk & l;
endmodule
module leaf #(parameter int N = 0) (input logic clk, rst_n, en, input logic [31:0] d, output logic [31:0] q, r, output logic [7:0] c, output logic [31:0] sum);
    logic g;
    gate u(clk, en, g);
    always_ff @(posedge g or negedge rst_n) if (!rst_n) q <= N; else q <= d + N;
    always_ff @(negedge g) r <= q ^ {4{8'(N)}};
    always_ff @(posedge g) c <= c + 1;
    // Too many registers to store at once: a commit compares and copies them together.
    logic [7:0] a0, a1, a2, a3;
    logic [15:0] b0, b1;
    logic [31:0] e0, e1;
    always_ff @(posedge g) begin
        a0 <= d[7:0]; a1 <= a0 + 1; a2 <= a1 ^ d[15:8]; a3 <= a2;
        b0 <= {a3, a0}; b1 <= b0 + d[31:16];
        e0 <= e1 + 1; e1 <= {b1, b0};
    end
    assign sum = e0 + e1 + {a0, a1, a2, a3} + {b0, b1};
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    localparam int M = 96;
    int n = 0;
    logic [31:0] q[M], r[M], sum[M], x;
    logic [7:0] c[M];
    logic [M-1:0] en, div = 0;
    logic rst_n = 0, half = 0, ripple = 0, both;
    logic [3:0] on_input = 0, on_ripple = 0, on_part = 0, on_both = 0;
    always_ff @(posedge clk) begin
        n <= n + 1;
        rst_n <= n > 2 && n != 40;
        en <= '0;
        en[s[6:0] % M] <= 1;
        en[n % M] <= n[2];
        half <= ~half;                    // A register that is a clock
        div <= div + 96'(s[7:0]) * 96'h1_0000_0001;
    end
    always @(posedge half) ripple = ~ripple; // A clock that a process stores at once
    always_ff @(posedge ripple) on_ripple <= on_ripple + 1;
    always_ff @(posedge hold) on_input <= on_input + 1; // An input that is a clock
    always_ff @(negedge div[37]) on_part <= on_part + 1; // One bit of a register
    assign both = half ^ ripple;
    always_ff @(posedge both or negedge hold) if (!hold) on_both <= on_both + 4'd3; else on_both <= on_both + 1;
    for (genvar i = 0; i < M; ++i) leaf #(i) u(clk, rst_n, en[i], s ^ {div[i], 31'(i)}, q[i], r[i], c[i], sum[i]);
    always_comb begin
        x = 0;
        for (int i = 0; i < M; ++i) x = {x[30:0], x[31]} ^ q[i] ^ (r[i] + 32'(c[i])) ^ sum[i];
    end
    always @(posedge clk) begin
        $display("%0d %h %h %h %h %h", n, x, on_input, on_ripple, on_part, on_both);
        if (n == 300) $finish;
    end
endmodule
