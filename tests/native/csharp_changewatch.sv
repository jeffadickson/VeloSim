// Memories made of latches and clock gates, as in gate-level models. Hundreds of processes wait for changes of a few
// signals each, and a model should only look at those with a new input.
module latch_ram #(int WORDS = 16, int BITS = 8, int SEED = 1) (input logic clk, we, re, hold, input logic [3:0] wa, ra, input logic [BITS-1:0] wd, output logic [BITS-1:0] q);
    logic we_lat, re_lat;
    logic [3:0] wa_lat, ra_lat;
    logic [BITS-1:0] wd_lat;
    logic [BITS-1:0] cells[0:WORDS-1];
    logic [WORDS-1:0] word_clk;
    initial begin we_lat = 0; re_lat = 0; wa_lat = 0; ra_lat = 0; wd_lat = 0; q = 0; end
    always @(clk or hold or we) if (!clk & !hold) we_lat <= we;
    always @(clk or hold or wa) if (!clk & !hold) wa_lat <= wa;
    always @(clk or hold or wd) if (!clk & !hold) wd_lat <= wd;
    always @(clk or re) if (!clk) re_lat <= re;
    always @(clk or ra) if (!clk) ra_lat <= ra;
    for (genvar i = 0; i < WORDS; ++i) begin : word
        logic [BITS-1:0] held;
        initial held = BITS'(i * SEED);
        assign word_clk[i] = clk & we_lat & (wa_lat == 4'(i));
        always @(word_clk[i] or wd_lat) if (word_clk[i]) held <= wd_lat;
        assign cells[i] = held;
    end
    wire [BITS-1:0] row = cells[ra_lat];
    always @(row or re_lat or clk) if (clk & re_lat) q <= row;
endmodule
module t(input logic clk, input logic [31:0] s, input logic hold);
    localparam int N = 8;
    int n = 0;
    logic [7:0] q[N];
    logic [79:0] wide, wide_seen = 0;
    int wakes = 0, edges = 0, both = 0;
    logic [7:0] mix = 0;
    for (genvar g = 0; g < N; ++g)
        latch_ram #(.SEED(g + 3)) ram(clk, s[g], s[g + 8], hold, s[11:8] ^ 4'(g), s[15:12], s[23:16] + 8'(g), q[g]);
    assign wide = {q[0], s, q[1], s ^ 32'h55aa55aa};
    always @(wide) begin wide_seen <= wide_seen ^ wide; wakes <= wakes + 1; end
    logic en = 0;
    always @(clk or s) if (!clk) en <= s[3];
    wire gated = clk & en;
    always @(posedge gated) edges <= edges + 1;
    always @(posedge hold or s[5]) both <= both + 1; // An edge or a change
    always @(q[2] or q[3] or q[7]) mix <= mix + q[2] + (q[3] << 1) + (q[7] ^ 8'h5a);
    always @(posedge clk) begin
        n <= n + 1;
        $display("%0d %h %h %h %h %h | %h %0d %0d %0d %h", n, q[0], q[1], q[2], q[3], q[7], wide_seen, wakes, edges, both, mix);
        if (n == 300) begin $write("*-* All Finished *-*\n"); $finish; end
    end
endmodule
